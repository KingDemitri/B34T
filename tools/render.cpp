// Offline renderer for the B34T engine: plays every style and sister style through the built-in kit
// and writes WAVs plus a few numbers (levels, how often bars repeat).
//   B34TRender <out dir> [bars] [style filter]
#include "BtEngine.h"
#include <cstdio>
#include <map>
#include <set>

using namespace bt;

static void writeWav (const std::string& path, const std::vector<float>& L, const std::vector<float>& R, int sr)
{
    FILE* f = std::fopen (path.c_str(), "wb");
    if (! f) { std::printf ("can't write %s\n", path.c_str()); return; }
    const uint32_t n = (uint32_t) L.size(), dataBytes = n * 2 * 4;
    auto u32 = [f] (uint32_t v) { std::fwrite (&v, 4, 1, f); };
    auto u16 = [f] (uint16_t v) { std::fwrite (&v, 2, 1, f); };
    std::fwrite ("RIFF", 1, 4, f); u32 (36 + dataBytes); std::fwrite ("WAVEfmt ", 1, 8, f);
    u32 (16); u16 (3); u16 (2); u32 ((uint32_t) sr); u32 ((uint32_t) sr * 8); u16 (8); u16 (32);
    std::fwrite ("data", 1, 4, f); u32 (dataBytes);
    for (uint32_t i = 0; i < n; ++i) { std::fwrite (&L[i], 4, 1, f); std::fwrite (&R[i], 4, 1, f); }
    std::fclose (f);
}

struct Result { double peak = 0, rms = 0; std::array<double, kRoles> roleRms {}; bool finite = true; };

static Result render (const GenSettings& g, const TimeSpec& ts, double bpm, int bars, const MixParams& mp, std::vector<float>& L, std::vector<float>& R,
                      const PoolSet* pools = nullptr)
{
    const int sr = 48000, block = 256;
    Engine eng;
    eng.prepare (sr);
    if (pools) eng.setPools (pools);
    Sequencer seq;
    double lenQ = 0;
    for (int b = 0; b < bars; ++b) { auto bi = barByIndex (ts, b); lenQ = bi.hostStart + bi.hostLen; }
    const int total = (int) (lenQ * 60.0 / bpm * sr) + sr;
    L.assign ((size_t) total, 0.0f); R.assign ((size_t) total, 0.0f);
    std::vector<std::vector<float>> roleBuf (kRoles * 2, std::vector<float> (block));
    std::vector<float*> ptrs (kRoles * 2);
    std::array<SeqEvent, Sequencer::kMaxEvents> ev;
    Result res;
    std::array<double, kRoles> acc {};
    const double qps = bpm / 60.0 / sr;
    for (int pos = 0; pos < total; pos += block)
    {
        const int n = std::min (block, total - pos);
        for (auto& b : roleBuf) std::fill (b.begin(), b.end(), 0.0f);
        for (int i = 0; i < kRoles * 2; ++i) ptrs[(size_t) i] = roleBuf[(size_t) i].data();
        const double q = pos * qps;
        const int ne = q < lenQ ? seq.process (g, ts, q, qps, n, true, ev.data()) : 0;
        int at = 0;
        for (int e = 0; e < ne; ++e)
        {
            if (q + ev[(size_t) e].offset * qps >= lenQ) continue;
            eng.render (ptrs.data(), at, ev[(size_t) e].offset - at);
            at = ev[(size_t) e].offset;
            eng.trigger (ev[(size_t) e].role, ev[(size_t) e].vel, ev[(size_t) e].pick, ev[(size_t) e].tone, mp);
        }
        eng.render (ptrs.data(), at, n - at);
        const float og = std::pow (10.0f, (mp.outDb + sisterAt (g.style, g.sister).trimDb) / 20.0f);
        for (int i = 0; i < n; ++i)
        {
            float l = 0, r = 0;
            for (int ro = 0; ro < kRoles; ++ro)
            {
                const float a = roleBuf[(size_t) ro * 2][(size_t) i], b = roleBuf[(size_t) ro * 2 + 1][(size_t) i];
                l += a; r += b;
                acc[(size_t) ro] += 0.5 * (a * a + b * b);
            }
            l *= og; r *= og;
            L[(size_t) (pos + i)] = l; R[(size_t) (pos + i)] = r;
            if (! std::isfinite (l) || ! std::isfinite (r)) res.finite = false;
            res.peak = std::max (res.peak, (double) std::max (std::abs (l), std::abs (r)));
            res.rms += 0.5 * (l * l + r * r);
        }
    }
    res.rms = std::sqrt (res.rms / total);
    for (int r = 0; r < kRoles; ++r) res.roleRms[(size_t) r] = std::sqrt (acc[(size_t) r] / total);
    return res;
}

static double db (double x) { return 20.0 * std::log10 (std::max (x, 1e-9)); }

// how much the bars repeat: per bar, the set of (role, 1/32 slot) hit positions
static void repeatStats (const GenSettings& g, const TimeSpec& ts, int bars, double& exactPct, double& samePct)
{
    auto bh = std::make_unique<BarHits>();
    std::vector<std::set<std::pair<int, int>>> sets;
    for (int b = 0; b < bars; ++b)
    {
        Generator::generate (g, barByIndex (ts, b), *bh);
        std::set<std::pair<int, int>> s;
        for (int r = 0; r < kRoles; ++r)
            for (int i = 0; i < bh->role[(size_t) r].n; ++i)
                s.insert ({ r, (int) std::lround (bh->role[(size_t) r].h[(size_t) i].t * 8.0) });
        sets.push_back (s);
    }
    int exact = 0; double same = 0;
    for (int b = 2; b < bars; ++b) // compare with two bars back (the patterns are two-bar phrases)
    {
        if (sets[(size_t) b] == sets[(size_t) b - 2]) ++exact;
        int common = 0;
        for (auto& x : sets[(size_t) b]) common += sets[(size_t) b - 2].count (x) ? 1 : 0;
        same += (double) common / std::max<size_t> (1, std::max (sets[(size_t) b].size(), sets[(size_t) b - 2].size()));
    }
    exactPct = 100.0 * exact / std::max (1, bars - 2);
    samePct = 100.0 * same / std::max (1, bars - 2);
}

int main (int argc, char** argv)
{
    const std::string outDir = argc > 1 ? argv[1] : "renders";
    const int bars = argc > 2 ? std::atoi (argv[2]) : 8;
    const std::string filter = argc > 3 ? argv[3] : "";
    MixParams mp;
    int bad = 0;
    std::printf ("%-28s %7s %7s %6s %6s   kick  snare  hat  ohat  perc  toms  cym  clap\n", "style", "peak", "rms", "exact%", "same%");
    for (int s = 0; s < numStyles(); ++s)
    {
        const auto& st = styleAt (s);
        for (int k = 0; k < (int) st.sisters.size(); ++k)
        {
            const auto& sis = st.sisters[(size_t) k];
            const std::string name = st.name + " - " + sis.name;
            if (! filter.empty() && name.find (filter) == std::string::npos) continue;
            GenSettings g;
            g.style = s; g.sister = k; g.seed = 7; g.swing = sis.swing; g.variation = 0.5f; g.fills = 0.5f;
            TimeSpec ts;
            std::vector<float> L, R;
            const Result r = render (g, ts, sis.bpm, bars, mp, L, R);
            double ex, same;
            repeatStats (g, ts, 64, ex, same);
            std::printf ("%-28s %7.1f %7.1f %6.0f %6.0f  ", name.c_str(), db (r.peak), db (r.rms), ex, same);
            for (int ro = 0; ro < kRoles; ++ro) std::printf ("%5.0f ", r.roleRms[(size_t) ro] > 0 ? db (r.roleRms[(size_t) ro]) : -99.0);
            std::printf ("%s\n", r.finite ? "" : "  NOT FINITE");
            if (! r.finite || r.peak > 1.5) ++bad;
            char fn[256];
            std::snprintf (fn, sizeof fn, "%s/%02d%d %s.wav", outDir.c_str(), s, k, name.c_str());
            writeWav (fn, L, R, 48000);
        }
    }
    // odd meters and polyrhythm
    struct Odd { const char* name; int style, sister, num, den; const char* grp; bool ab; int bnum, bden, ba, bb; double speedB; int polyRole, steps, hits; };
    const Odd odd[] = {
        { "Jungle in 7-8", 4, 0, 7, 8, "", false, 4, 4, 1, 1, 1.0, -1, 0, 0 },
        { "Garage in 5-4", 3, 0, 5, 4, "", false, 4, 4, 1, 1, 1.0, -1, 0, 0 },
        { "Halftime in 13-16", 6, 0, 13, 16, "", false, 4, 4, 1, 1, 1.0, -1, 0, 0 },
        { "Trap 4-4 into 7-8", 0, 0, 4, 4, "", true, 7, 8, 2, 1, 1.0, -1, 0, 0 },
        { "Drill hats in 5", 1, 0, 4, 4, "", false, 4, 4, 1, 1, 1.0, Hat, 5, 5 },
        { "Grime 9-8 as 2+2+2+3", 2, 0, 9, 8, "2+2+2+3", false, 4, 4, 1, 1, 1.0, -1, 0, 0 },
        { "Metal 4-4 to 3-4 faster", 7, 1, 4, 4, "", true, 3, 4, 2, 2, 1.25, -1, 0, 0 },
        { "Gqom in 13-5", 5, 0, 13, 5, "", false, 4, 4, 1, 1, 1.0, -1, 0, 0 },
    };
    for (auto& o : odd)
    {
        if (! filter.empty() && std::string (o.name).find (filter) == std::string::npos) continue;
        GenSettings g;
        g.style = o.style; g.sister = o.sister; g.seed = 11; g.swing = sisterAt (o.style, o.sister).swing;
        TimeSpec ts;
        ts.a.num = o.num; ts.a.den = o.den;
        if (o.grp[0]) parseGroups (o.grp, ts.a);
        ts.ab = o.ab; ts.b.num = o.bnum; ts.b.den = o.bden; ts.barsA = o.ba; ts.barsB = o.bb; ts.speedB = o.speedB;
        if (o.polyRole >= 0) { g.role[(size_t) o.polyRole].poly = PolyRhythm; g.role[(size_t) o.polyRole].steps = o.steps; g.role[(size_t) o.polyRole].hits = o.hits; }
        std::vector<float> L, R;
        const Result r = render (g, ts, sisterAt (o.style, o.sister).bpm, bars, mp, L, R);
        std::printf ("%-28s %7.1f %7.1f %s\n", o.name, db (r.peak), db (r.rms), r.finite ? "" : "NOT FINITE");
        if (! r.finite || r.peak > 1.5) ++bad;
        writeWav (outDir + "/odd " + o.name + ".wav", L, R, 48000);
    }
    return bad;
}
