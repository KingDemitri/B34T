#pragma once
// B34T core types: kit roles, step patterns (parsed from short strings), hashing.
// Portable: no JUCE.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <atomic>
#include <cstring>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

namespace bt
{
constexpr int kRoles = 8;
enum Role { Kick = 0, Snare, Hat, OpenHat, Perc, Toms, Cymbal, Extra };

inline const char* roleName (int r)
{
    static const char* n[] = { "Kick", "Snare", "Hat", "Open Hat", "Perc", "Toms", "Cymbal", "Clap" };
    return n[std::clamp (r, 0, kRoles - 1)];
}
inline const char* roleKey (int r)
{
    static const char* n[] = { "kick", "snare", "hat", "ohat", "perc", "toms", "cym", "clap" };
    return n[std::clamp (r, 0, kRoles - 1)];
}

// ---------------------------------------------------------------- hashing / random
inline uint64_t mix64 (uint64_t x)
{
    x += 0x9e3779b97f4a7c15ull;
    x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ull;
    x = (x ^ (x >> 27)) * 0x94d049bb133111ebull;
    return x ^ (x >> 31);
}
inline uint64_t hashOf (uint64_t a, uint64_t b, uint64_t c = 0, uint64_t d = 0)
{
    return mix64 (mix64 (mix64 (mix64 (a) ^ b) ^ c) ^ d);
}

struct Rng
{
    uint64_t s;
    explicit Rng (uint64_t seed) : s (seed ? seed : 0x1234567ull) {}
    uint64_t next() { s = mix64 (s); return s; }
    float uni() { return (float) (next() >> 40) / 16777216.0f; }       // [0, 1)
    float bi() { return uni() * 2.0f - 1.0f; }                           // [-1, 1)
    bool chance (float p) { return uni() < p; }
    int below (int n) { return n <= 1 ? 0 : (int) (next() % (uint64_t) n); }
};

// ---------------------------------------------------------------- step patterns
constexpr int kMaxCells = 64; // up to 8 cells per beat over 8 beats

enum RollType : uint8_t { RNone = 0, R2, R3, RTrip, RTrip6, RFlam, kNumRolls };
inline const char* rollName (int r)
{
    static const char* n[] = { "None", "2 per step (1/32)", "3 per step", "Triplet over 2 steps", "6 over 2 steps", "Flam" };
    return n[std::clamp (r, 0, (int) kNumRolls - 1)];
}

// levels: 0 off, 1 ghost, 2 soft, 3 normal, 4 accent (an accent is an anchor: variation never moves or drops it)
inline float levelVel (int l)
{
    static const float v[] = { 0.0f, 0.34f, 0.58f, 0.8f, 1.0f };
    return v[std::clamp (l, 0, 4)];
}

struct RolePattern
{
    uint8_t res = 4;   // cells per beat (a beat is a quarter note)
    uint8_t beats = 8; // 4: one bar that repeats; 8: a two-bar phrase
    std::array<uint8_t, kMaxCells> lvl {}, roll {}, tone {};

    int cells() const { return (int) res * (int) beats; }
    bool empty() const
    {
        for (int i = 0; i < cells(); ++i) if (lvl[(size_t) i] > 0) return false;
        return true;
    }
    uint64_t hash() const
    {
        uint64_t h = hashOf (res, beats);
        for (int i = 0; i < cells(); ++i)
            h = hashOf (h, lvl[(size_t) i], roll[(size_t) i], tone[(size_t) i]);
        return h;
    }
    bool operator== (const RolePattern& o) const { return hash() == o.hash(); }

    // the same pattern at another grid (e.g. to edit it as triplets): nearest cell wins
    RolePattern resampled (int newRes) const
    {
        RolePattern p;
        p.res = (uint8_t) std::clamp (newRes, 1, 8);
        p.beats = 8;
        for (int i = 0; i < cells() * (beats == 4 ? 2 : 1); ++i)
        {
            const int src = i % cells();
            if (lvl[(size_t) src] == 0) continue;
            const double t = (double) i / res;
            const int k = std::clamp ((int) std::lround (t * p.res), 0, p.cells() - 1);
            if (lvl[(size_t) src] >= p.lvl[(size_t) k])
            {
                p.lvl[(size_t) k] = lvl[(size_t) src];
                p.roll[(size_t) k] = roll[(size_t) src];
                p.tone[(size_t) k] = tone[(size_t) src];
            }
        }
        return p;
    }
    RolePattern asTwoBars() const
    {
        if (beats == 8) return *this;
        RolePattern p = *this;
        p.beats = 8;
        const int n = cells();
        for (int i = 0; i < n; ++i)
        {
            p.lvl[(size_t) (i + n)] = lvl[(size_t) i];
            p.roll[(size_t) (i + n)] = roll[(size_t) i];
            p.tone[(size_t) (i + n)] = tone[(size_t) i];
        }
        return p;
    }
};

// Pattern strings. Optional "N:" prefix sets cells per beat (default 4 = 1/16s). Spaces and '|' are ignored.
//   .  rest       g ghost   o soft   x normal   X accent (anchor)
//   r  2 hits in the step (1/32s)    R 3 hits in the step
//   t  3 hits over 2 steps (1/16 triplets at a 1/16 grid)    T 6 hits over 2 steps
//   f  flam
//   h m l  normal hit with tone 1/2/3 (toms: high/mid/low; perc: cowbell/shaker/clave; cymbal: crash/-/china)
//   H M L  accented
// A string covering 4 beats repeats every bar; 8 beats makes a two-bar phrase.
inline RolePattern parsePattern (const char* s)
{
    RolePattern p;
    if (s == nullptr) return p;
    int res = 4;
    if (s[0] >= '1' && s[0] <= '8' && s[1] == ':') { res = s[0] - '0'; s += 2; }
    p.res = (uint8_t) res;
    int n = 0;
    for (const char* c = s; *c != 0 && n < kMaxCells; ++c)
    {
        const char ch = *c;
        if (ch == ' ' || ch == '|') continue;
        uint8_t l = 0, r = 0, t = 0;
        switch (ch)
        {
            case 'g': l = 1; break;
            case 'o': l = 2; break;
            case 'x': l = 3; break;
            case 'X': l = 4; break;
            case 'r': l = 3; r = R2; break;
            case 'R': l = 3; r = R3; break;
            case 't': l = 3; r = RTrip; break;
            case 'T': l = 3; r = RTrip6; break;
            case 'f': l = 3; r = RFlam; break;
            case 'h': l = 3; t = 1; break;
            case 'm': l = 3; t = 2; break;
            case 'l': l = 3; t = 3; break;
            case 'H': l = 4; t = 1; break;
            case 'M': l = 4; t = 2; break;
            case 'L': l = 4; t = 3; break;
            default: break;
        }
        p.lvl[(size_t) n] = l; p.roll[(size_t) n] = r; p.tone[(size_t) n] = t;
        ++n;
    }
    p.beats = (uint8_t) (n <= res * 4 ? 4 : 8);
    return p;
}

// add-weights: digits 0-9 per cell (where variation may add a hit, and how likely)
struct AddMask
{
    uint8_t res = 4, beats = 4;
    std::array<uint8_t, kMaxCells> w {};
    bool any = false;
};
inline AddMask parseAdds (const char* s)
{
    AddMask m;
    if (s == nullptr) return m;
    int res = 4;
    if (s[0] >= '1' && s[0] <= '8' && s[1] == ':') { res = s[0] - '0'; s += 2; }
    m.res = (uint8_t) res;
    int n = 0;
    for (const char* c = s; *c != 0 && n < kMaxCells; ++c)
    {
        if (*c == ' ' || *c == '|') continue;
        const int d = (*c >= '0' && *c <= '9') ? *c - '0' : 0;
        m.w[(size_t) n++] = (uint8_t) d;
        if (d > 0) m.any = true;
    }
    m.beats = (uint8_t) (n <= res * 4 ? 4 : 8);
    return m;
}
} // namespace bt
