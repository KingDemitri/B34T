#pragma once
// Meters, the A <-> B timeline, and the bar generator.
// A bar is a pure function of (settings, seed, bar index): playback, jumping around the
// song and the MIDI export all produce the same hits.
#include "BtStyles.h"

namespace bt
{
// ================================================================ meters
struct Meter
{
    int num = 4, den = 4;
    std::array<uint8_t, 32> grp {}; // optional grouping in pulses (e.g. 3+2+2 for 7/8); used when it sums to num
    int nGrp = 0;
    bool operator== (const Meter& o) const
    {
        if (num != o.num || den != o.den || nGrp != o.nGrp) return false;
        for (int i = 0; i < nGrp; ++i) if (grp[(size_t) i] != o.grp[(size_t) i]) return false;
        return true;
    }
};

// "3+2+2" -> groups; returns false (and no groups) when it doesn't parse or doesn't add up to num
inline bool parseGroups (const std::string& s, Meter& m)
{
    m.nGrp = 0;
    int cur = 0, sum = 0;
    bool any = false;
    for (char c : s + "+")
    {
        if (c >= '0' && c <= '9') { cur = cur * 10 + (c - '0'); any = true; }
        else if (c == '+' || c == ' ' || c == ',' || c == '-')
        {
            if (any)
            {
                if (cur <= 0 || m.nGrp >= 32) { m.nGrp = 0; return false; }
                m.grp[(size_t) m.nGrp++] = (uint8_t) std::min (cur, 255);
                sum += cur;
            }
            cur = 0; any = false;
        }
        else { m.nGrp = 0; return false; }
    }
    if (m.nGrp == 0 || sum != m.num) { m.nGrp = 0; return false; }
    return true;
}

inline std::string groupsString (const Meter& m)
{
    std::string s;
    for (int i = 0; i < m.nGrp; ++i) { if (i) s += "+"; s += std::to_string ((int) m.grp[(size_t) i]); }
    return s;
}

inline int nearestPow2 (int den)
{
    den = std::clamp (den, 1, 32);
    int best = 1;
    for (int p = 1; p <= 32; p *= 2)
        if (std::abs (p - den) <= std::abs (best - den)) best = p; // ties go to the larger
    return best;
}

constexpr int kMaxBarCells = 64;
struct BarLayout
{
    int n = 4;
    std::array<double, kMaxBarCells> start {}, len {}; // in unscaled quarters
    double unscaled = 4.0;   // bar length before scaling
    double scale = 1.0;      // odd denominators (5, 7, 3...) squeeze or stretch the whole bar
    double length() const { return unscaled * scale; }
};

// Cells are beat-sized pieces of the bar that the 4/4 patterns are read into.
inline BarLayout layoutBar (const Meter& m)
{
    BarLayout L;
    const int num = std::clamp (m.num, 1, 64);
    const int den = std::clamp (m.den, 1, 32);
    const int d2 = nearestPow2 (den);
    L.scale = (double) d2 / (double) den;
    const double pulseQ = 4.0 / d2;
    // no allocation here: this runs on the audio thread
    double cells[256];
    int nc = 0;
    auto push = [&] (double c) { if (nc < 256) cells[nc++] = c; };
    if (m.nGrp > 0)
    {
        for (int i = 0; i < m.nGrp; ++i) push (m.grp[(size_t) i] * pulseQ);
    }
    else if (d2 <= 4)
    {
        const int perPulse = (int) std::lround (pulseQ); // quarters per pulse: 1, 2 or 4
        for (int i = 0; i < num; ++i)
            for (int k = 0; k < perPulse; ++k) push (1.0);
    }
    else
    {
        const int p = d2 / 4; // pulses per quarter
        const int full = num / p, rem = num % p;
        for (int i = 0; i < full; ++i) push (1.0);
        if (rem > 0)
        {
            const bool merge = nc > 0 && (p == 2 || rem == 1 || (p == 8 && rem <= 2));
            if (merge) cells[nc - 1] += rem * pulseQ;
            else push (rem * pulseQ);
        }
    }
    while (nc > kMaxBarCells)
    {
        int k = 0;
        for (int i = 0; i < nc; i += 2) cells[k++] = cells[i] + (i + 1 < nc ? cells[i + 1] : 0.0);
        nc = k;
    }
    L.n = nc;
    double t = 0;
    for (int i = 0; i < L.n; ++i) { L.start[(size_t) i] = t; L.len[(size_t) i] = cells[i]; t += cells[i]; }
    L.unscaled = t;
    return L;
}

// which beat of the 4/4 reference each cell plays
inline void cellMap (int K, bool halftime, int* out)
{
    auto small = [halftime] (int k, int* o)
    {
        if (k == 1) o[0] = 0;
        else if (k == 2) { o[0] = 0; o[1] = halftime ? 2 : 1; }
        else if (k == 3) { o[0] = 0; o[1] = 1; o[2] = 2; }
    };
    if (K <= 3) { small (K, out); return; }
    const int full = (K / 4) * 4;
    for (int i = 0; i < full; ++i) out[i] = i % 4;
    small (K - full, out + full);
}

// ================================================================ the A <-> B timeline
struct TimeSpec
{
    Meter a, b;
    bool ab = false;
    int barsA = 2, barsB = 1;
    double speedB = 1.0; // B plays this much faster than A (the clock always runs at A's tempo)
};

struct BarInfo
{
    int64_t index = 0;
    double hostStart = 0, hostLen = 4; // in clock quarters (the host's, or the free-running clock's)
    double patStart = 0, patLen = 4;   // in pattern quarters (B's run at its own speed)
    double speed = 1.0;
    bool isB = false, firstOfSection = false, lastOfSection = false;
    BarLayout lay;
};

inline BarInfo barByIndex (const TimeSpec& ts, int64_t index)
{
    BarInfo bi;
    index = std::max<int64_t> (0, index);
    const BarLayout la = layoutBar (ts.a);
    if (! ts.ab)
    {
        const double qa = la.length();
        bi.index = index; bi.lay = la;
        bi.hostStart = bi.patStart = (double) index * qa;
        bi.hostLen = bi.patLen = qa;
        bi.firstOfSection = index == 0;
        return bi;
    }
    const BarLayout lb = layoutBar (ts.b);
    const int na = std::max (1, ts.barsA), nb = std::max (1, ts.barsB);
    const double qa = la.length(), qb = lb.length(), sp = std::clamp (ts.speedB, 0.05, 20.0);
    const double hostCycle = na * qa + nb * qb / sp, patCycle = na * qa + nb * qb;
    const int64_t c = index / (na + nb);
    const int within = (int) (index % (na + nb));
    bi.index = index;
    if (within < na)
    {
        bi.lay = la; bi.isB = false; bi.speed = 1.0;
        bi.hostStart = (double) c * hostCycle + within * qa;
        bi.patStart = (double) c * patCycle + within * qa;
        bi.hostLen = bi.patLen = qa;
        bi.firstOfSection = within == 0; bi.lastOfSection = within == na - 1;
    }
    else
    {
        const int j = within - na;
        bi.lay = lb; bi.isB = true; bi.speed = sp;
        bi.hostStart = (double) c * hostCycle + na * qa + j * qb / sp;
        bi.patStart = (double) c * patCycle + na * qa + j * qb;
        bi.hostLen = qb / sp; bi.patLen = qb;
        bi.firstOfSection = j == 0; bi.lastOfSection = j == nb - 1;
    }
    return bi;
}

inline int64_t barIndexAt (const TimeSpec& ts, double hostQ)
{
    hostQ = std::max (0.0, hostQ);
    const double qa = layoutBar (ts.a).length();
    if (! ts.ab) return (int64_t) std::floor (hostQ / qa + 1e-9);
    const double qb = layoutBar (ts.b).length(), sp = std::clamp (ts.speedB, 0.05, 20.0);
    const int na = std::max (1, ts.barsA), nb = std::max (1, ts.barsB);
    const double hostCycle = na * qa + nb * qb / sp;
    const int64_t c = (int64_t) std::floor (hostQ / hostCycle + 1e-12);
    double x = hostQ - (double) c * hostCycle;
    int64_t idx = c * (na + nb);
    if (x < na * qa - 1e-9) return idx + std::min<int64_t> (na - 1, (int64_t) std::floor (x / qa + 1e-9));
    x -= na * qa;
    return idx + na + std::min<int64_t> (nb - 1, (int64_t) std::floor (x / (qb / sp) + 1e-9));
}

inline BarInfo barAt (const TimeSpec& ts, double hostQ) { return barByIndex (ts, barIndexAt (ts, hostQ)); }

// ================================================================ generator settings
enum PolyMode { PolyOff = 0, PolyRhythm, PolyMeter };
inline double polyRateQuarters (int i)
{
    static const double q[] = { 1.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125 };
    return q[std::clamp (i, 0, 5)];
}
inline const char* polyRateName (int i)
{
    static const char* n[] = { "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32" };
    return n[std::clamp (i, 0, 5)];
}

struct RoleGen
{
    float vary = 1.0f;     // 0..2: this role's share of the variation
    int poly = PolyOff;
    int steps = 5, hits = 5, rotate = 0;
    double span = 0.0;     // polyrhythm: spread the steps over this many beats (0 = the bar)
    int rate = 3;          // polymeter: step length (polyRateQuarters)
};

struct GenSettings
{
    int style = 0, sister = 0;
    uint32_t seed = 1;
    float variation = 0.5f, busy = 0.5f, fills = 0.5f, swing = 0.0f, humanize = 0.2f;
    int phrase = 4;
    std::array<RoleGen, kRoles> role {};
    std::array<RolePattern, kRoles> custom {};
    std::array<bool, kRoles> hasCustom {};

    uint64_t hash() const
    {
        auto f = [] (float x) { uint32_t b; std::memcpy (&b, &x, 4); return (uint64_t) b; };
        uint64_t h = hashOf ((uint64_t) style, (uint64_t) sister, seed, (uint64_t) phrase);
        h = hashOf (h, f (variation), f (busy), f (fills));
        h = hashOf (h, f (swing), f (humanize));
        for (int r = 0; r < kRoles; ++r)
        {
            const auto& g = role[(size_t) r];
            h = hashOf (h, f (g.vary), (uint64_t) g.poly, (uint64_t) (g.steps * 131 + g.hits * 7 + g.rotate));
            h = hashOf (h, (uint64_t) (g.span * 1000.0), (uint64_t) g.rate, hasCustom[(size_t) r] ? custom[(size_t) r].hash() : 0);
        }
        return h;
    }
};

// ================================================================ generated hits
struct Hit
{
    double t = 0;     // pattern quarters from the bar start
    float vel = 0.8f;
    uint32_t pick = 0; // 0 = the role's main sound; anything else asks for a varied one
    uint8_t tone = 0;
};

constexpr int kMaxHits = 768;
struct RoleHits
{
    int n = 0;
    std::array<Hit, kMaxHits> h {};
    void clear() { n = 0; }
    void add (const Hit& x) { if (n < kMaxHits) h[(size_t) n++] = x; }
    bool near (double t, double tol) const
    {
        for (int i = 0; i < n; ++i) if (std::abs (h[(size_t) i].t - t) < tol) return true;
        return false;
    }
    // two hits of the same role closer than tol become one (the louder): stacked copies would just add up in phase
    void dedupe (double tol)
    {
        int w = 0;
        for (int i = 0; i < n; ++i)
        {
            if (w > 0 && h[(size_t) i].t - h[(size_t) (w - 1)].t < tol)
            {
                if (h[(size_t) i].vel > h[(size_t) (w - 1)].vel) h[(size_t) (w - 1)] = h[(size_t) i];
            }
            else h[(size_t) w++] = h[(size_t) i];
        }
        n = w;
    }
    void sort()
    {
        for (int i = 1; i < n; ++i)
        {
            Hit x = h[(size_t) i];
            int j = i - 1;
            while (j >= 0 && h[(size_t) j].t > x.t) { h[(size_t) (j + 1)] = h[(size_t) j]; --j; }
            h[(size_t) (j + 1)] = x;
        }
    }
};

struct BarHits
{
    int64_t index = -1;
    uint64_t settingsHash = 0;
    double length = 4.0; // pattern quarters
    bool fill = false;
    std::array<RoleHits, kRoles> role {};
};

// the pattern a role plays as its base (custom, or the style's main pattern)
inline const RolePattern* basePattern (const GenSettings& g, int role)
{
    if (g.hasCustom[(size_t) role]) return &g.custom[(size_t) role];
    const auto& rr = sisterAt (g.style, g.sister).r[(size_t) role];
    return rr.pats.empty() ? nullptr : &rr.pats[0];
}

inline bool euclidOn (int i, int hits, int steps, int rotate)
{
    if (steps <= 0 || hits <= 0) return false;
    const int k = ((i + rotate) % steps + steps) % steps;
    return (k * hits) % steps < hits;
}

// ================================================================ the generator
class Generator
{
public:
    static bool isFillBar (const GenSettings& g, const BarInfo& bi)
    {
        if (g.fills <= 0.001f) return false;
        const bool phraseEnd = ((bi.index + 1) % std::max (1, g.phrase)) == 0;
        if (! phraseEnd && ! bi.lastOfSection) return false;
        Rng r (hashOf (g.seed, (uint64_t) bi.index, 0xF111ull));
        return r.chance (0.25f + 0.75f * g.fills);
    }

    static void generate (const GenSettings& g, const BarInfo& bi, BarHits& out)
    {
        const Sister& sis = sisterAt (g.style, g.sister);
        const BarLayout& L = bi.lay;
        out.index = bi.index;
        out.length = L.length();
        out.settingsHash = g.hash();
        for (auto& r : out.role) r.clear();

        int map[kMaxBarCells] {};
        cellMap (L.n, sis.halftime, map);

        const bool fill = isFillBar (g, bi);
        out.fill = fill;
        double fillStart = 1e9;
        if (fill)
        {
            Rng fr (hashOf (g.seed, (uint64_t) bi.index, 0xF112ull));
            const int nCells = (L.n >= 4 && fr.chance (0.35f + 0.3f * g.fills)) ? 2 : 1;
            fillStart = L.start[(size_t) std::max (0, L.n - nCells)];
        }

        const float busyDrop = std::max (0.0f, 0.5f - g.busy) * 1.6f;
        const float addScale = std::clamp (g.busy * 2.0f, 0.0f, 2.0f);

        for (int r = 0; r < kRoles; ++r)
        {
            RoleHits& o = out.role[(size_t) r];
            const RoleGen& rg = g.role[(size_t) r];
            const float v = std::clamp (g.variation * rg.vary, 0.0f, 1.5f);
            Rng rng (hashOf (g.seed, (uint64_t) bi.index, (uint64_t) r, 1));

            if (rg.poly != PolyOff)
            {
                genPoly (g, bi, r, rg, v, rng, o);
                continue;
            }

            const RoleRules& rr = sis.r[(size_t) r];
            const RolePattern* pat = nullptr;
            if (g.hasCustom[(size_t) r]) pat = &g.custom[(size_t) r];
            else if (! rr.pats.empty())
            {
                // which of the style's patterns this two-bar block uses: the main one, more often the less variation
                Rng blk (hashOf (g.seed, (uint64_t) (bi.index >> 1), (uint64_t) r, 2));
                float total = 0, ws[16] {};
                const int np = std::min ((int) rr.pats.size(), 16);
                for (int i = 0; i < np; ++i) { ws[i] = rr.w[(size_t) i] * (i == 0 ? 1.0f : std::min (1.5f, v * 1.5f)); total += ws[i]; }
                float x = blk.uni() * total;
                int pick = 0;
                for (int i = 0; i < np; ++i) { if (x < ws[i]) { pick = i; break; } x -= ws[i]; }
                pat = &rr.pats[(size_t) pick];
            }
            const bool isFillRole = fill && fillClears (sis.fill, r);

            if (pat != nullptr)
            {
                const int res = pat->res;
                const int half = (pat->beats == 8 && (bi.index & 1)) ? 4 : 0;
                for (int c = 0; c < L.n; ++c)
                {
                    const int b = map[c];
                    const double cs = L.start[(size_t) c], cl = L.len[(size_t) c];
                    const int nk = (int) std::floor (cl * res + 1e-6);
                    for (int k = 0; k < nk; ++k)
                    {
                        const int ci = half * res + (b * res + k) % (4 * res);
                        const int lvl = pat->lvl[(size_t) ci];
                        if (lvl == 0) continue;
                        double t = cs + (double) k / res;
                        if (isFillRole && t >= fillStart - 1e-9) continue;
                        const bool anchor = lvl >= 4;
                        int roll = pat->roll[(size_t) ci];
                        if (! anchor)
                        {
                            if (rng.chance (rr.drop * v)) continue;
                            if (busyDrop > 0 && rng.chance (busyDrop * (lvl <= 2 ? 1.3f : 0.8f))) continue;
                            if (rng.chance (rr.move * v))
                            {
                                const double nt = t + (rng.chance (0.5f) ? 1.0 : -1.0) / res;
                                if (nt >= cs - 1e-9 && nt < cs + cl - 1e-9 && ! (isFillRole && nt >= fillStart - 1e-9)) t = nt;
                            }
                        }
                        if (roll == RNone && rng.chance (rr.roll * v)) roll = (res == 4 && rng.chance (0.5f)) ? RTrip : R2;
                        float vel = levelVel (lvl) * (1.0f + 0.08f * v * rng.bi());
                        emit (g, L, o, t, vel, roll, pat->tone[(size_t) ci], res, rr.late, pickFor (rng, v, rg), rng);
                    }
                    // variation may add hits where the style allows them
                    const AddMask& am = rr.adds;
                    if (am.any && v > 0.0f && addScale > 0.0f && rr.add > 0.0f)
                    {
                        const int mres = am.res;
                        const int mhalf = (am.beats == 8 && (bi.index & 1)) ? 4 : 0;
                        const int mk = (int) std::floor (cl * mres + 1e-6);
                        for (int k = 0; k < mk; ++k)
                        {
                            const int w = am.w[(size_t) (mhalf * mres + (b * mres + k) % (4 * mres))];
                            if (w == 0) continue;
                            const double t = cs + (double) k / mres;
                            if (isFillRole && t >= fillStart - 1e-9) continue;
                            if (! rng.chance (rr.add * v * addScale * (float) w / 9.0f)) continue;
                            if (o.near (t * L.scale, 0.02)) continue;
                            const float vel = levelVel (w >= 5 ? 2 : 1) * (1.0f + 0.1f * rng.bi());
                            emit (g, L, o, t, vel, RNone, 0, mres, rr.late, pickFor (rng, v, rg), rng);
                        }
                    }
                }
            }
        }

        if (fill) addFill (g, sis, bi, fillStart, out);

        // a crash to open a phrase or a section (after the first bar)
        if (bi.index > 0 && g.fills > 0.001f && g.role[Cymbal].poly == PolyOff
            && (bi.firstOfSection || bi.index % std::max (1, g.phrase) == 0))
        {
            Rng cr (hashOf (g.seed, (uint64_t) bi.index, 0xC4A5ull));
            if (cr.chance (0.3f + 0.7f * g.fills) && ! out.role[Cymbal].near (0.0, 0.01))
                out.role[Cymbal].add ({ 0.0, 0.95f, 0, 1 });
        }
        for (auto& r : out.role) { r.sort(); r.dedupe (1.0 / 96.0); }
    }

private:
    static uint32_t pickFor (Rng& rng, float v, const RoleGen& rg)
    {
        (void) rg;
        if (rng.chance (0.35f * std::min (1.0f, v))) return 1u + (uint32_t) (rng.next() & 0xffffffu);
        return 0;
    }

    static bool fillClears (FillType f, int r)
    {
        switch (f)
        {
            case FillToms:      return r == Kick || r == Snare || r == Hat || r == OpenHat || r == Perc || r == Toms;
            case FillSnareRoll: return r == Snare || r == Hat || r == OpenHat || r == Perc;
            case FillBreak:     return r == Kick || r == Snare || r == Hat || r == OpenHat || r == Perc;
            case FillDrop:      return r == Kick || r == Hat || r == OpenHat || r == Perc || r == Toms || r == Snare || r == Extra;
            case FillBlast:     return r == Kick || r == Snare || r == Hat || r == OpenHat || r == Cymbal || r == Toms;
            default:            return false;
        }
    }

    // place one written hit (with its roll), applying swing, push/pull and humanise
    static void emit (const GenSettings& g, const BarLayout& L, RoleHits& o, double t, float vel, int roll, int tone, int res,
                      float late, uint32_t pick, Rng& rng)
    {
        const double step = 1.0 / std::max (1, res);
        // swing: the off 1/16s move toward a triplet feel
        const double q16 = t * 4.0;
        if (g.swing > 0.0f && std::abs (q16 - std::round (q16)) < 1e-6 && ((int64_t) std::llround (q16) & 1))
            t += g.swing / 12.0;
        t += late * 0.25;
        auto put = [&] (double tt, float vv)
        {
            tt += g.humanize * 0.012 * rng.bi();
            vv *= 1.0f + g.humanize * 0.15f * rng.bi();
            tt *= L.scale;
            if (tt < 0.0) tt = 0.0;
            if (tt >= L.length()) return;
            o.add ({ tt, std::clamp (vv, 0.05f, 1.0f), pick, (uint8_t) tone });
        };
        switch (roll)
        {
            case R2:     put (t, vel * 0.9f); put (t + step / 2, vel * 0.75f); break;
            case R3:     for (int i = 0; i < 3; ++i) put (t + step * i / 3.0, vel * (0.7f + 0.1f * i)); break;
            case RTrip:  for (int i = 0; i < 3; ++i) put (t + 2.0 * step * i / 3.0, vel * (0.72f + 0.12f * i)); break;
            case RTrip6: for (int i = 0; i < 6; ++i) put (t + 2.0 * step * i / 6.0, vel * (0.55f + 0.08f * i)); break;
            case RFlam:  put (t - step * 0.18, vel * 0.5f); put (t, vel); break;
            default:     put (t, vel); break;
        }
    }

    static void genPoly (const GenSettings& g, const BarInfo& bi, int r, const RoleGen& rg, float v, Rng& rng, RoleHits& o)
    {
        (void) r;
        const int N = std::clamp (rg.steps, 1, 64);
        const int K = std::clamp (rg.hits, 0, N);
        double C;
        double base = 0.0; // cycle origin in pattern quarters (absolute)
        if (rg.poly == PolyRhythm)
        {
            if (rg.span <= 0.0) { C = bi.patLen; base = bi.patStart; }
            else C = rg.span;
        }
        else C = N * polyRateQuarters (rg.rate);
        C = std::max (C, 1e-3);
        const double p0 = bi.patStart, p1 = bi.patStart + bi.patLen;
        const double rel0 = p0 - base;
        int64_t c = (int64_t) std::floor (rel0 / C + 1e-9);
        for (; base + (double) c * C < p1 - 1e-9 && o.n < kMaxHits; ++c)
        {
            for (int i = 0; i < N; ++i)
            {
                const double T = base + (double) c * C + (double) i * C / N;
                if (T < p0 - 1e-9 || T >= p1 - 1e-9) continue;
                if (! euclidOn (i, K, N, rg.rotate)) continue;
                const bool accent = ((i + rg.rotate) % N + N) % N == 0;
                if (! accent && rng.chance (0.12f * v)) continue;
                float vel = accent ? 1.0f : 0.78f;
                vel *= 1.0f + 0.06f * v * rng.bi();
                const double t = std::max (0.0, T - p0 + g.humanize * 0.012 * rng.bi());
                const uint32_t pick = pickFor (rng, v, rg);
                if (! accent && rng.chance (0.08f * v))
                {
                    const double d = C / N / 2.0;
                    o.add ({ t, std::clamp (vel * 0.9f, 0.05f, 1.0f), pick, 0 });
                    if (t + d < bi.patLen) o.add ({ t + d, std::clamp (vel * 0.7f, 0.05f, 1.0f), pick, 0 });
                }
                else o.add ({ t, std::clamp (vel, 0.05f, 1.0f), pick, 0 });
            }
        }
    }

    static void addFill (const GenSettings& g, const Sister& sis, const BarInfo& bi, double fs, BarHits& out)
    {
        const BarLayout& L = bi.lay;
        const double fe = L.unscaled;
        Rng rng (hashOf (g.seed, (uint64_t) bi.index, 0xF113ull));
        auto add = [&] (int role, double t, float vel, int tone = 0)
        {
            if (g.role[(size_t) role].poly != PolyOff) return; // a role on its own cycle keeps going
            const double tt = std::clamp (t + g.humanize * 0.008 * rng.bi(), 0.0, fe - 1e-6) * L.scale;
            out.role[(size_t) role].add ({ tt, std::clamp (vel, 0.05f, 1.0f), 0, (uint8_t) tone });
        };
        const int n16 = std::max (1, (int) std::lround ((fe - fs) * 4.0));
        switch (sis.fill)
        {
            case FillToms:
            {
                for (int k = 0; k < n16; ++k)
                {
                    const int tone = 1 + std::min (2, k * 3 / n16);
                    if (k == 0) add (Snare, fs, 0.9f);
                    else add (Toms, fs + k * 0.25, 0.75f + 0.25f * k / n16, tone);
                    if ((k & 1) == 0) add (Kick, fs + k * 0.25, 0.7f);
                }
                break;
            }
            case FillSnareRoll:
            {
                if (rng.chance (0.5f))
                {
                    // snare roll: 1/16s then 1/32s, getting louder
                    const int n = n16 * 2;
                    for (int k = 0; k < n; ++k)
                    {
                        const bool firstHalf = k < n / 2;
                        if (firstHalf && (k & 1)) continue;
                        add (Snare, fs + k * 0.125, 0.4f + 0.6f * k / n);
                    }
                }
                else
                {
                    // hat roll (triplet 1/32s) over the end, the snare stays on its beat
                    add (Snare, fs, 1.0f);
                    const int n = n16 * 3;
                    for (int k = 0; k < n; ++k) add (Hat, fs + k / 12.0, 0.45f + 0.5f * k / n);
                }
                break;
            }
            case FillBreak:
            {
                for (int k = 0; k < n16; ++k)
                {
                    const double t = fs + k * 0.25;
                    if (k == n16 - 1) { add (Snare, t, 1.0f); continue; }
                    if (rng.chance (0.6f)) add (Snare, t, 0.35f + 0.6f * rng.uni());
                    else if (rng.chance (0.35f)) add (Kick, t, 0.8f);
                    if (rng.chance (0.15f)) add (Snare, t + 0.125, 0.4f);
                }
                break;
            }
            case FillDrop:
            {
                // a gap, then a stab on the last 1/16
                add (Extra, fe - 0.25, 0.9f);
                if (rng.chance (0.5f)) add (Perc, fe - 0.5, 0.6f, 1);
                break;
            }
            case FillBlast:
            {
                for (int k = 0; k < n16; ++k)
                {
                    add (Kick, fs + k * 0.25, 0.85f);
                    add (Toms, fs + k * 0.25, 0.8f + 0.2f * k / n16, 1 + std::min (2, k * 3 / n16));
                }
                break;
            }
        }
    }
};
} // namespace bt
