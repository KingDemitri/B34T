#pragma once
// The kit (a basic built-in synthesised kit, or your samples per role), the voices,
// and the sequencer that turns generated bars into sample-accurate hits.
#include "BtGen.h"

namespace bt
{
// ================================================================ samples
constexpr int kMaxPool = 32;
constexpr double kMaxSampleSec = 20.0;

struct Sample
{
    std::vector<float> l, r; // r empty = mono
    double sampleRate = 48000.0;
    std::string name, path;
    int frames() const { return (int) l.size(); }
};
using SamplePtr = std::shared_ptr<const Sample>;

struct PoolSet
{
    std::array<std::vector<SamplePtr>, kRoles> role;
    uint64_t generation = 0;
};
using PoolPtr = std::shared_ptr<const PoolSet>;

// trims silence in front of the hit; false if the sound is silent
inline bool prepareSample (Sample& s)
{
    if (s.l.empty()) return false;
    const int n = (int) s.l.size();
    float peak = 0.0f;
    for (int i = 0; i < n; ++i)
    {
        const float a = std::max (std::abs (s.l[(size_t) i]), s.r.empty() ? 0.0f : std::abs (s.r[(size_t) i]));
        if (! std::isfinite (a)) { s.l[(size_t) i] = 0; if (! s.r.empty()) s.r[(size_t) i] = 0; continue; }
        peak = std::max (peak, a);
    }
    if (peak < 1e-5f) return false;
    const float thr = peak * 0.001f; // -60 dB below the peak
    int first = 0;
    while (first < n - 1 && std::abs (s.l[(size_t) first]) < thr && (s.r.empty() || std::abs (s.r[(size_t) first]) < thr)) ++first;
    first = std::max (0, first - (int) (0.0005 * s.sampleRate)); // keep half a millisecond before the attack
    if (first > 0)
    {
        s.l.erase (s.l.begin(), s.l.begin() + first);
        if (! s.r.empty()) s.r.erase (s.r.begin(), s.r.begin() + first);
    }
    return s.l.size() >= 16;
}

// ================================================================ per-role mix settings
enum PickMode { PickVaried = 0, PickCycle, PickRandom, PickFirst };
struct RoleMix
{
    float levelDb = 0.0f, pan = 0.0f, tune = 0.0f, decay = 1.0f;
    bool mute = false, solo = false;
    int pick = PickVaried;
};
struct MixParams
{
    std::array<RoleMix, kRoles> role {};
    float outDb = 0.0f;
};

// ================================================================ built-in kit
enum SynthType { SKick = 0, SSnare, SHat, SOHat, SRim, SCowbell, SShaker, SClave, STomHi, STomMid, STomLo, SCrash, SRide, SChina, SClap, kSynthTypes };

inline int synthTypeFor (int role, int tone)
{
    switch (role)
    {
        case Kick: return SKick;
        case Snare: return SSnare;
        case Hat: return SHat;
        case OpenHat: return SOHat;
        case Perc: return tone == 1 ? SCowbell : tone == 2 ? SShaker : tone == 3 ? SClave : SRim;
        case Toms: return tone == 1 ? STomHi : tone == 3 ? STomLo : STomMid;
        case Cymbal: return tone == 1 ? SCrash : tone == 3 ? SChina : SRide;
        default: return SClap;
    }
}

struct Voice
{
    bool active = false;
    int role = 0, type = 0;
    float gl = 0, gr = 0;
    int age = 0;
    float kill = 1.0f, killStep = 0.0f; // fade-out when choked or stolen
    // sample playback
    const Sample* smp = nullptr;
    uint64_t gen = 0;
    double pos = 0, inc = 1, stopAt = 0, fadeLen = 1;
    // synthesis
    double t = 0, dt = 0;
    int64_t n = 0;                      // samples since the hit
    float e[4] {}, m[4] {};             // envelopes (multiplied by m every sample)
    float cf[3] {};                     // cached filter coefficients
    float decay = 1.0f, pitch = 1.0f;
    double ph[6] {};
    double ph0 = 0;
    uint32_t noise = 1;
    float z[6] {};
};

class Engine
{
public:
    static constexpr int kVoices = 64;
    static constexpr int kPerRole = 10;

    void prepare (double sampleRate)
    {
        sr = sampleRate > 1000.0 ? sampleRate : 48000.0;
        allOff();
    }
    void setPools (const PoolSet* p) { pools = p; if (p) currentGen = p->generation; }
    const PoolSet* getPools() const { return pools; }
    uint64_t oldestGenerationInUse() const { return oldestGen.load(); }
    void allOff()
    {
        for (auto& v : voices) v.active = false;
        updateOldest();
    }

    // starts a hit now (the caller renders up to the hit's position first)
    void trigger (int role, float vel, uint32_t pick, int tone, const MixParams& mp)
    {
        role = std::clamp (role, 0, kRoles - 1);
        const RoleMix& rm = mp.role[(size_t) role];
        bool anySolo = false;
        for (auto& r : mp.role) anySolo |= r.solo;
        if (rm.mute || (anySolo && ! rm.solo)) return;

        if (role == Hat) // a closed hat chokes the open hat
            for (auto& v : voices) if (v.active && v.role == OpenHat) startKill (v, 0.008);

        // voice: a free one, else the oldest of this role if it has too many, else the oldest overall
        int count = 0, oldestRole = -1, oldestAny = -1, freeIdx = -1;
        for (int i = 0; i < kVoices; ++i)
        {
            auto& v = voices[(size_t) i];
            if (! v.active) { if (freeIdx < 0) freeIdx = i; continue; }
            if (v.role == role) { ++count; if (oldestRole < 0 || v.age > voices[(size_t) oldestRole].age) oldestRole = i; }
            if (oldestAny < 0 || v.age > voices[(size_t) oldestAny].age) oldestAny = i;
        }
        if (count >= kPerRole && oldestRole >= 0) startKill (voices[(size_t) oldestRole], 0.004);
        int idx = freeIdx;
        if (idx < 0) { idx = oldestAny; }
        if (idx < 0) return;
        Voice& v = voices[(size_t) idx];
        v = Voice();
        v.active = true;
        v.role = role;
        v.age = 0;
        for (auto& o : voices) if (o.active) ++o.age;

        const float velGain = 0.18f + 0.82f * std::pow (std::clamp (vel, 0.0f, 1.0f), 1.6f);
        const float g = velGain * std::pow (10.0f, rm.levelDb / 20.0f);
        const float pan = std::clamp (rm.pan, -1.0f, 1.0f);
        v.gl = g * std::cos ((pan + 1.0f) * 0.25f * (float) M_PI) * 1.41421356f;
        v.gr = g * std::sin ((pan + 1.0f) * 0.25f * (float) M_PI) * 1.41421356f;
        v.pitch = std::pow (2.0f, rm.tune / 12.0f);
        v.decay = std::clamp (rm.decay, 0.05f, 4.0f);

        const auto* pool = pools != nullptr ? &pools->role[(size_t) role] : nullptr;
        if (pool != nullptr && ! pool->empty())
        {
            const int n = (int) pool->size();
            int i = 0;
            switch (rm.pick)
            {
                case PickCycle: i = (int) (cycleCounter[(size_t) role]++ % (uint32_t) n); break;
                case PickRandom:
                {
                    i = (int) (rng.next() % (uint64_t) n);
                    if (n > 1 && i == lastPick[(size_t) role]) i = (i + 1 + (int) (rng.next() % (uint64_t) (n - 1))) % n;
                    break;
                }
                case PickFirst: i = 0; break;
                default: i = pick == 0 ? 0 : (int) (pick % (uint32_t) n); break;
            }
            if (tone > 0 && n > 1 && rm.pick == PickVaried) i = (tone - 1) % n;
            lastPick[(size_t) role] = i;
            const Sample* s = (*pool)[(size_t) i].get();
            v.smp = s;
            v.gen = currentGen;
            v.pos = 0;
            v.inc = s->sampleRate / sr * v.pitch;
            const double len = (double) s->frames();
            v.fadeLen = std::max (1.0, 0.02 * s->sampleRate);
            v.stopAt = v.decay >= 0.999f ? len : std::max (v.fadeLen, len * v.decay);
        }
        else
        {
            v.smp = nullptr;
            v.type = synthTypeFor (role, tone);
            v.dt = 1.0 / sr;
            v.noise = (uint32_t) (rng.next() | 1u);
            // tiny per-hit differences so repeated hits don't sound like a copy machine
            const float drift = 1.0f + 0.012f * (float) ((int) (rng.next() % 2001) - 1000) / 1000.0f;
            v.pitch *= drift;
            for (int k = 0; k < 6; ++k) v.ph[k] = (double) (rng.next() % 1000) / 1000.0;
            initEnvelopes (v);
        }
        updateOldest();
    }

    // adds every voice into per-role stereo buffers: out[role * 2 + ch][start .. start + n)
    void render (float* const* out, int start, int n)
    {
        if (n <= 0) return;
        for (auto& v : voices)
        {
            if (! v.active) continue;
            float* L = out[v.role * 2] + start;
            float* R = out[v.role * 2 + 1] + start;
            if (v.smp != nullptr) renderSample (v, L, R, n);
            else renderSynth (v, L, R, n);
        }
        updateOldest();
    }

    double tailSeconds (const MixParams& mp) const
    {
        double t = 0.5;
        for (int r = 0; r < kRoles; ++r)
            t = std::max (t, (r == Cymbal ? 6.0 : r == OpenHat ? 2.0 : 1.5) * mp.role[(size_t) r].decay);
        if (pools != nullptr)
            for (auto& v : pools->role)
                for (auto& s : v) t = std::max (t, (double) s->frames() / s->sampleRate * 4.0); // pitched down two octaves at most
        return std::min (t, 90.0);
    }

    int activeVoices() const
    {
        int n = 0;
        for (auto& v : voices) n += v.active ? 1 : 0;
        return n;
    }

private:
    void startKill (Voice& v, double sec)
    {
        const float step = (float) (1.0 / std::max (1.0, sec * sr));
        if (v.killStep <= 0.0f || step > v.killStep) v.killStep = step;
    }

    void updateOldest()
    {
        uint64_t o = currentGen;
        for (auto& v : voices) if (v.active && v.smp != nullptr) o = std::min (o, v.gen);
        oldestGen.store (o);
    }

    void renderSample (Voice& v, float* L, float* R, int n)
    {
        const Sample& s = *v.smp;
        const int len = s.frames();
        const bool stereo = ! s.r.empty();
        for (int i = 0; i < n; ++i)
        {
            if (v.pos >= v.stopAt || v.pos >= (double) (len - 1) || v.kill <= 0.0f) { v.active = false; return; }
            const int i0 = (int) v.pos;
            const float fr = (float) (v.pos - i0);
            const int i1 = std::min (i0 + 1, len - 1);
            float a = s.l[(size_t) i0] + fr * (s.l[(size_t) i1] - s.l[(size_t) i0]);
            float b = stereo ? s.r[(size_t) i0] + fr * (s.r[(size_t) i1] - s.r[(size_t) i0]) : a;
            float env = v.kill;
            const double toEnd = v.stopAt - v.pos;
            if (toEnd < v.fadeLen) env *= (float) (toEnd / v.fadeLen);
            if (v.killStep > 0.0f) v.kill -= v.killStep;
            L[i] += a * env * v.gl;
            R[i] += b * env * v.gr;
            v.pos += v.inc;
        }
    }

    // ---------------------------------------------------------------- the synthesised kit
    float noiseOf (Voice& v)
    {
        v.noise ^= v.noise << 13; v.noise ^= v.noise >> 17; v.noise ^= v.noise << 5;
        return (float) (v.noise & 0xffffff) / 8388608.0f - 1.0f;
    }
    float coef (double hz) const { return (float) (1.0 - std::exp (-2.0 * M_PI * std::min (hz, sr * 0.45) / sr)); }
    static float lp (float& z, float x, float a) { z += a * (x - z); return z; }
    static float hp (float& z, float x, float a) { z += a * (x - z); return x - z; }

    float metal (Voice& v, float mul)
    {
        static const double f[6] = { 205.3, 304.4, 369.6, 522.7, 540.0, 800.0 };
        float s = 0.0f;
        for (int k = 0; k < 6; ++k)
        {
            v.ph[k] += f[k] * mul * v.pitch / sr;
            if (v.ph[k] >= 1.0) v.ph[k] -= 1.0;
            s += v.ph[k] < 0.5 ? 1.0f : -1.0f;
        }
        return s / 6.0f;
    }

    // levels of the built-in sounds against each other (measured: first 100 ms of a full-velocity hit)
    static float typeGain (int type)
    {
        static const float dB[kSynthTypes] = { -12.7f, -11.5f, 1.4f, -1.6f, -10.7f, -13.4f, -15.1f, -16.3f, -14.7f, -14.7f, -14.7f, -5.7f, -9.0f, -9.2f, -9.9f };
        static const auto g = [] { std::array<float, kSynthTypes> a {}; for (int i = 0; i < kSynthTypes; ++i) a[(size_t) i] = std::pow (10.0f, dB[i] / 20.0f); return a; }();
        return g[(size_t) std::clamp (type, 0, kSynthTypes - 1)];
    }

    float mulFor (double tau) const { return (float) std::exp (-1.0 / std::max (1.0, tau * sr)); }
    void setEnv (Voice& v, int k, double tau) const { v.e[k] = 1.0f; v.m[k] = mulFor (tau); }

    // envelope time constants per sound (decay scales the long ones)
    void initEnvelopes (Voice& v) const
    {
        const double d = v.decay;
        switch (v.type)
        {
            case SKick:    setEnv (v, 0, 0.34 * d); setEnv (v, 1, 0.028); setEnv (v, 2, 0.0018); break;
            case SSnare:   setEnv (v, 0, 0.07 * d); setEnv (v, 1, 0.01); setEnv (v, 2, 0.15 * d); break;
            case SHat:     setEnv (v, 0, 0.04 * d); break;
            case SOHat:    setEnv (v, 0, 0.33 * d); break;
            case SRim:     setEnv (v, 0, 0.018 * d); setEnv (v, 1, 0.002); break;
            case SCowbell: setEnv (v, 0, 0.012); setEnv (v, 1, 0.16 * d); break;
            case SShaker:  setEnv (v, 0, 0.006); setEnv (v, 1, 0.06 * d); break;
            case SClave:   setEnv (v, 0, 0.03 * d); break;
            case STomHi: case STomMid: case STomLo: setEnv (v, 0, 0.28 * d); setEnv (v, 1, 0.035); setEnv (v, 2, 0.004); break;
            case SCrash:   setEnv (v, 0, 0.0015); setEnv (v, 1, 1.5 * d); break;
            case SChina:   setEnv (v, 0, 0.0015); setEnv (v, 1, 0.9 * d); break;
            case SRide:    setEnv (v, 0, 0.0015); setEnv (v, 1, 0.7 * d); setEnv (v, 2, 0.25 * d); break;
            default:       setEnv (v, 0, 0.0035); setEnv (v, 1, 0.13 * d); break; // clap: bursts, then the tail
        }
    }

    void renderSynth (Voice& v, float* L, float* R, int n)
    {
        const float p = v.pitch;
        const double twoPi = 2.0 * M_PI;
        const int64_t burst1 = (int64_t) (0.0095 * sr), burst2 = (int64_t) (0.019 * sr), tailStart = (int64_t) (0.026 * sr);
        const int64_t minLen = (int64_t) (0.05 * sr), maxLen = (int64_t) (12.0 * sr);
        for (int i = 0; i < n; ++i)
        {
            float x = 0.0f, env = 1.0f;
            float* e = v.e;
            switch (v.type)
            {
                case SKick:
                {
                    v.ph0 += 50.0 * p * (1.0 + 2.4 * e[1]) / sr;
                    env = e[0];
                    const float click = noiseOf (v) * e[2] * 0.35f;
                    x = (float) std::tanh (1.6 * std::sin (twoPi * v.ph0)) * 0.95f * env + click;
                    break;
                }
                case SSnare:
                {
                    v.ph0 += 182.0 * p * (1.0 + 0.25 * e[1]) / sr;
                    const float body = (float) std::sin (twoPi * v.ph0) * e[0] * 0.55f;
                    float nz = noiseOf (v);
                    nz = hp (v.z[0], nz, coefOf (v, 0, 1100.0 * p));
                    nz = lp (v.z[1], nz, coefOf (v, 1, 9000.0));
                    x = (body + nz * e[2] * 1.1f) * 0.8f;
                    env = std::max (e[0], e[2]);
                    break;
                }
                case SHat:
                case SOHat:
                {
                    float m = metal (v, 1.0f) * 0.7f + noiseOf (v) * 0.5f;
                    m = hp (v.z[0], m, coefOf (v, 0, 6500.0 * p));
                    m = hp (v.z[1], m, coefOf (v, 0, 6500.0 * p));
                    m = lp (v.z[2], m, coefOf (v, 1, 14000.0));
                    env = e[0];
                    x = m * env * (v.type == SHat ? 0.75f : 0.6f);
                    break;
                }
                case SRim:
                {
                    v.ph0 += 1700.0 * p / sr;
                    v.ph[0] += 820.0 * p / sr;
                    env = e[0];
                    x = ((float) (std::sin (twoPi * v.ph0) * 0.6 + std::sin (twoPi * v.ph[0]) * 0.4) * env + noiseOf (v) * e[1] * 0.3f) * 0.7f;
                    break;
                }
                case SCowbell:
                {
                    v.ph[0] += 540.0 * p / sr; v.ph[0] -= std::floor (v.ph[0]);
                    v.ph[1] += 800.0 * p / sr; v.ph[1] -= std::floor (v.ph[1]);
                    float sq = (v.ph[0] < 0.5 ? 0.5f : -0.5f) + (v.ph[1] < 0.5 ? 0.5f : -0.5f);
                    sq = hp (v.z[0], sq, coefOf (v, 0, 500.0));
                    sq = lp (v.z[1], sq, coefOf (v, 1, 3200.0));
                    env = 0.6f * e[0] + 0.4f * e[1];
                    x = sq * env * 0.55f;
                    break;
                }
                case SShaker:
                {
                    const float nz = hp (v.z[0], noiseOf (v), coefOf (v, 0, 5000.0 * p));
                    env = (1.0f - e[0]) * e[1];
                    x = nz * env * 0.8f;
                    break;
                }
                case SClave:
                {
                    v.ph0 += 2500.0 * p / sr;
                    env = e[0];
                    x = (float) std::sin (twoPi * v.ph0) * env * 0.6f;
                    break;
                }
                case STomHi:
                case STomMid:
                case STomLo:
                {
                    const double base = v.type == STomHi ? 205.0 : v.type == STomMid ? 148.0 : 104.0;
                    v.ph0 += base * p * (1.0 + 0.4 * e[1]) / sr;
                    env = e[0];
                    x = (float) std::tanh (1.3 * std::sin (twoPi * v.ph0)) * env * 0.85f + noiseOf (v) * e[2] * 0.15f;
                    break;
                }
                case SCrash:
                case SChina:
                case SRide:
                {
                    const bool ride = v.type == SRide;
                    const double f = (v.type == SChina ? 2200.0 : ride ? 5200.0 : 3600.0) * p;
                    float m = metal (v, ride ? 1.9f : 1.45f) * 0.8f + noiseOf (v) * (ride ? 0.25f : 0.6f);
                    m = hp (v.z[0], m, coefOf (v, 0, f));
                    m = hp (v.z[1], m, coefOf (v, 0, f));
                    m = lp (v.z[2], m, coefOf (v, 1, ride ? 11000.0 : 13000.0));
                    env = (1.0f - e[0]) * e[1];
                    float bell = 0.0f;
                    if (ride)
                    {
                        v.ph0 += 2950.0 * p / sr;
                        bell = (float) std::sin (twoPi * v.ph0) * e[2] * 0.18f;
                    }
                    x = (m * (ride ? 0.45f : 0.55f) + bell) * env;
                    break;
                }
                default: // clap
                {
                    float nz = noiseOf (v);
                    nz = hp (v.z[0], nz, coefOf (v, 0, 900.0 * p));
                    nz = lp (v.z[1], nz, coefOf (v, 1, 2600.0 * p));
                    nz = lp (v.z[2], nz, coefOf (v, 2, 5000.0));
                    if (v.n == burst1 || v.n == burst2) e[0] = 1.0f;
                    const float tail = v.n >= tailStart ? 0.75f * e[1] : 0.0f;
                    env = std::max (e[0], tail);
                    x = nz * env * 2.4f;
                    break;
                }
            }
            // envelopes move on (the clap's tail waits for its bursts)
            for (int k = 0; k < 4; ++k)
                if (! (v.type == SClap && k == 1 && v.n < tailStart)) e[k] *= v.m[k];
            if (v.killStep > 0.0f) { v.kill -= v.killStep; if (v.kill <= 0.0f) { v.active = false; return; } }
            x *= v.kill * typeGain (v.type);
            L[i] += x * v.gl;
            R[i] += x * v.gr;
            ++v.n;
            if ((v.n > minLen && env < 1e-3f) || v.n > maxLen) { v.active = false; return; }
        }
    }

    // filter coefficients are worked out once per voice (cached in slots 0-2)
    float coefOf (Voice& v, int slot, double hz)
    {
        if (v.cf[slot] <= 0.0f) v.cf[slot] = coef (hz);
        return v.cf[slot];
    }

    double sr = 48000.0;
    std::array<Voice, kVoices> voices {};
    const PoolSet* pools = nullptr;
    uint64_t currentGen = 0;
    std::atomic<uint64_t> oldestGen { 0 };
    std::array<uint32_t, kRoles> cycleCounter {};
    std::array<int, kRoles> lastPick {};
    Rng rng { 0xB347ull };
};

// ================================================================ the sequencer
struct SeqEvent
{
    int offset = 0, role = 0;
    float vel = 0.8f;
    uint32_t pick = 0;
    uint8_t tone = 0;
};

class Sequencer
{
public:
    static constexpr int kMaxEvents = 1024;

    Sequencer() : bar (std::make_unique<BarHits>()) {}

    void reset() { bar->index = -1; currentBar = -1; }

    // hostQ: clock position (quarters) at the block start; qPerSample: quarters per sample
    int process (const GenSettings& g, const TimeSpec& ts, double hostQ, double qPerSample, int n, bool playing, SeqEvent* out)
    {
        if (! playing || n <= 0 || qPerSample <= 0.0) { phase = -1.0f; return 0; }
        const uint64_t h = hashOf (g.hash(), timeHash (ts));
        if (h != lastHash) { bar->index = -1; lastHash = h; }
        const double t0 = hostQ, t1 = hostQ + qPerSample * n;
        if (t1 <= 0.0) { phase = -1.0f; return 0; }
        int count = 0;
        int64_t idx = barIndexAt (ts, std::max (0.0, t0));
        for (int guard = 0; guard < 64; ++guard, ++idx)
        {
            const BarInfo bi = barByIndex (ts, idx);
            if (bi.hostStart >= t1 - 1e-12) break;
            if (bar->index != idx) { Generator::generate (g, bi, *bar); ++generation; }
            for (int r = 0; r < kRoles; ++r)
            {
                const RoleHits& rh = bar->role[(size_t) r];
                for (int i = 0; i < rh.n; ++i)
                {
                    const Hit& hit = rh.h[(size_t) i];
                    const double ht = bi.hostStart + hit.t / bi.speed;
                    if (ht < t0 - 1e-12 || ht >= t1 - 1e-12 || ht < 0.0) continue;
                    if (count >= kMaxEvents) break;
                    SeqEvent& e = out[count++];
                    e.offset = std::clamp ((int) ((ht - t0) / qPerSample), 0, n - 1);
                    e.role = r; e.vel = hit.vel; e.pick = hit.pick; e.tone = hit.tone;
                }
            }
            currentBar = idx;
            const double mid = std::max (0.0, t0);
            phase = (float) std::clamp ((mid - bi.hostStart) / std::max (1e-9, bi.hostLen), 0.0, 1.0);
            curIsB = bi.isB;
        }
        // in time order
        for (int i = 1; i < count; ++i)
        {
            SeqEvent x = out[i];
            int j = i - 1;
            while (j >= 0 && out[j].offset > x.offset) { out[j + 1] = out[j]; --j; }
            out[j + 1] = x;
        }
        return count;
    }

    const BarHits& currentHits() const { return *bar; }
    int64_t currentBar = -1;
    float phase = -1.0f;
    bool curIsB = false;
    uint32_t generation = 0;

    static uint64_t timeHash (const TimeSpec& ts)
    {
        uint64_t h = hashOf ((uint64_t) ts.a.num, (uint64_t) ts.a.den, (uint64_t) ts.b.num, (uint64_t) ts.b.den);
        h = hashOf (h, (uint64_t) ts.ab, (uint64_t) ts.barsA, (uint64_t) ts.barsB);
        h = hashOf (h, (uint64_t) (ts.speedB * 1e6), (uint64_t) ts.a.nGrp, (uint64_t) ts.b.nGrp);
        for (int i = 0; i < ts.a.nGrp; ++i) h = hashOf (h, 1, ts.a.grp[(size_t) i]);
        for (int i = 0; i < ts.b.nGrp; ++i) h = hashOf (h, 2, ts.b.grp[(size_t) i]);
        return h;
    }

private:
    std::unique_ptr<BarHits> bar;
    uint64_t lastHash = 0;
};

// ================================================================ offline: hits for the MIDI export and the renderer
struct TimedHit { double q; int role; float vel; uint8_t tone; uint32_t pick; }; // q: clock quarters from the start

inline std::vector<TimedHit> renderHits (const GenSettings& g, const TimeSpec& ts, int bars)
{
    std::vector<TimedHit> out;
    auto bh = std::make_unique<BarHits>();
    for (int b = 0; b < bars; ++b)
    {
        const BarInfo bi = barByIndex (ts, b);
        Generator::generate (g, bi, *bh);
        for (int r = 0; r < kRoles; ++r)
            for (int i = 0; i < bh->role[(size_t) r].n; ++i)
            {
                const Hit& h = bh->role[(size_t) r].h[(size_t) i];
                out.push_back ({ bi.hostStart + h.t / bi.speed, r, h.vel, h.tone, h.pick });
            }
    }
    std::stable_sort (out.begin(), out.end(), [] (const TimedHit& a, const TimedHit& b) { return a.q < b.q; });
    return out;
}
} // namespace bt
