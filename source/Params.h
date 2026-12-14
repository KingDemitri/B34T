#pragma once
// Every automatable parameter is declared once here: id, name, range, default, and how it
// reaches the engine. The parameter layout, the audio-thread read and the presets all use it.
#include <juce_audio_processors/juce_audio_processors.h>
#include "BtEngine.h"
#include <functional>

// everything the audio thread reads from the parameters
struct PlugParams
{
    bt::GenSettings gen;
    bt::MixParams mix;
    int numA = 4, denA = 4, numB = 7, denB = 8, barsA = 2, barsB = 1;
    bool ab = false;
    float bpm = 140.0f, bpmB = 140.0f, speedB = 1.0f;
    int sync = 0;     // 0 host, 1 free
    bool play = false;
    std::array<int, bt::kRoles> out {}; // 0 main, 1 own output
};

struct ParamDef
{
    enum Kind { Float, Choice, Int } kind;
    juce::String id, name;
    float lo = 0, hi = 1, def = 0, centre = 0; // centre > 0: skew so this value sits mid-travel
    juce::String unit;
    juce::StringArray choices;
    std::function<void (PlugParams&, float)> apply; // plain (denormalised) value
    bool groove = false;                            // presets set it (kit settings are left alone)
};

namespace b34t
{
inline const juce::StringArray& offOn() { static const juce::StringArray a { "Off", "On" }; return a; }
inline juce::String roleId (int r, const char* suffix) { return juce::String (bt::roleKey (r)) + "_" + suffix; }

inline juce::StringArray styleNames()
{
    juce::StringArray s;
    for (int i = 0; i < bt::numStyles(); ++i) s.add (bt::styleAt (i).name);
    return s;
}
inline juce::StringArray rateNames()
{
    juce::StringArray s;
    for (int i = 0; i < 6; ++i) s.add (bt::polyRateName (i));
    return s;
}

inline const std::vector<ParamDef>& paramTable()
{
    static const std::vector<ParamDef> table = [] {
        using P = PlugParams;
        std::vector<ParamDef> v;
        auto fl = [&] (juce::String id, juce::String name, float lo, float hi, float def, float centre, juce::String unit, bool groove,
                       std::function<void (P&, float)> f) {
            v.push_back ({ ParamDef::Float, id, name, lo, hi, def, centre, unit, {}, std::move (f), groove });
        };
        auto in = [&] (juce::String id, juce::String name, int lo, int hi, int def, bool groove, std::function<void (P&, float)> f) {
            v.push_back ({ ParamDef::Int, id, name, (float) lo, (float) hi, (float) def, 0, {}, {}, std::move (f), groove });
        };
        auto ch = [&] (juce::String id, juce::String name, juce::StringArray c, int def, bool groove, std::function<void (P&, float)> f) {
            v.push_back ({ ParamDef::Choice, id, name, 0, (float) c.size() - 1, (float) def, 0, {}, c, std::move (f), groove });
        };
        auto idx = [] (float x) { return (int) std::lround (x); };
        auto on = [] (float x) { return x > 0.5f; };

        // ---- the groove
        ch ("style", "Style", styleNames(), 0, true, [idx] (P& p, float x) { p.gen.style = idx (x); });
        ch ("sister", "Sister Style", { "1", "2", "3", "4" }, 0, true, [idx] (P& p, float x) { p.gen.sister = idx (x); });
        in ("seed", "Seed", 1, 9999, 1, true, [] (P& p, float x) { p.gen.seed = (uint32_t) std::lround (x); });
        fl ("variation", "Variation", 0, 100, 50, 0, "%", true, [] (P& p, float x) { p.gen.variation = x / 100.0f; });
        fl ("busy", "Busy", 0, 100, 50, 0, "%", true, [] (P& p, float x) { p.gen.busy = x / 100.0f; });
        fl ("fills", "Fills", 0, 100, 50, 0, "%", true, [] (P& p, float x) { p.gen.fills = x / 100.0f; });
        fl ("swing", "Swing", 0, 100, 0, 0, "%", true, [] (P& p, float x) { p.gen.swing = x / 100.0f; });
        fl ("humanize", "Humanize", 0, 100, 20, 0, "%", true, [] (P& p, float x) { p.gen.humanize = x / 100.0f; });
        ch ("phrase", "Phrase", { "2 bars", "4 bars", "8 bars", "16 bars" }, 1, true, [idx] (P& p, float x) { p.gen.phrase = 2 << std::clamp (idx (x), 0, 3); });

        // ---- clock and meter
        ch ("sync", "Sync", { "Host", "Free" }, 0, false, [idx] (P& p, float x) { p.sync = idx (x); });
        ch ("play", "Play (Free)", offOn(), 0, false, [on] (P& p, float x) { p.play = on (x); });
        fl ("bpm", "Tempo (Free)", 20.0f, 400.0f, 140.0f, 140.0f, "BPM", true, [] (P& p, float x) { p.bpm = x; });
        in ("sigNumA", "Time Sig A Beats", 1, 64, 4, true, [] (P& p, float x) { p.numA = (int) std::lround (x); });
        in ("sigDenA", "Time Sig A Note", 1, 32, 4, true, [] (P& p, float x) { p.denA = (int) std::lround (x); });
        ch ("abOn", "A-B Switch", offOn(), 0, true, [on] (P& p, float x) { p.ab = on (x); });
        in ("sigNumB", "Time Sig B Beats", 1, 64, 7, true, [] (P& p, float x) { p.numB = (int) std::lround (x); });
        in ("sigDenB", "Time Sig B Note", 1, 32, 8, true, [] (P& p, float x) { p.denB = (int) std::lround (x); });
        in ("barsA", "Bars of A", 1, 128, 2, true, [] (P& p, float x) { p.barsA = (int) std::lround (x); });
        in ("barsB", "Bars of B", 1, 128, 1, true, [] (P& p, float x) { p.barsB = (int) std::lround (x); });
        fl ("bpmB", "Tempo B (Free)", 20.0f, 400.0f, 140.0f, 140.0f, "BPM", true, [] (P& p, float x) { p.bpmB = x; });
        fl ("speedB", "Speed B (Host)", 0.25f, 4.0f, 1.0f, 1.0f, "x", true, [] (P& p, float x) { p.speedB = x; });

        // ---- the kit, per role
        for (int r = 0; r < bt::kRoles; ++r)
        {
            const juce::String N = juce::String (bt::roleName (r)) + " ";
            fl (roleId (r, "level"), N + "Level", -48.0f, 6.0f, 0.0f, 0, "dB", false, [r] (P& p, float x) { p.mix.role[(size_t) r].levelDb = x; });
            fl (roleId (r, "pan"), N + "Pan", -100.0f, 100.0f, 0.0f, 0, "%", false, [r] (P& p, float x) { p.mix.role[(size_t) r].pan = x / 100.0f; });
            fl (roleId (r, "tune"), N + "Tune", -24.0f, 24.0f, 0.0f, 0, "st", false, [r] (P& p, float x) { p.mix.role[(size_t) r].tune = x; });
            fl (roleId (r, "decay"), N + "Decay", 10.0f, 400.0f, 100.0f, 100.0f, "%", false, [r] (P& p, float x) { p.mix.role[(size_t) r].decay = x / 100.0f; });
            fl (roleId (r, "vary"), N + "Vary", 0.0f, 200.0f, 100.0f, 0, "%", true, [r] (P& p, float x) { p.gen.role[(size_t) r].vary = x / 100.0f; });
            ch (roleId (r, "mute"), N + "Mute", offOn(), 0, false, [r, on] (P& p, float x) { p.mix.role[(size_t) r].mute = on (x); });
            ch (roleId (r, "solo"), N + "Solo", offOn(), 0, false, [r, on] (P& p, float x) { p.mix.role[(size_t) r].solo = on (x); });
            ch (roleId (r, "out"), N + "Output", { "Main", "Own" }, 0, false, [r, idx] (P& p, float x) { p.out[(size_t) r] = idx (x); });
            ch (roleId (r, "pick"), N + "Pick", { "Varied", "Cycle", "Random", "First" }, 0, false, [r, idx] (P& p, float x) { p.mix.role[(size_t) r].pick = idx (x); });
            ch (roleId (r, "poly"), N + "Cycle", { "Style", "Polyrhythm", "Polymeter" }, 0, true, [r, idx] (P& p, float x) { p.gen.role[(size_t) r].poly = idx (x); });
            in (roleId (r, "steps"), N + "Steps", 1, 64, r == bt::Hat ? 5 : 7, true, [r] (P& p, float x) { p.gen.role[(size_t) r].steps = (int) std::lround (x); });
            in (roleId (r, "hits"), N + "Hits", 0, 64, r == bt::Hat ? 5 : 3, true, [r] (P& p, float x) { p.gen.role[(size_t) r].hits = (int) std::lround (x); });
            in (roleId (r, "rot"), N + "Rotate", 0, 63, 0, true, [r] (P& p, float x) { p.gen.role[(size_t) r].rotate = (int) std::lround (x); });
            fl (roleId (r, "span"), N + "Span", 0.0f, 64.0f, 0.0f, 0, "beats", true, [r] (P& p, float x) { p.gen.role[(size_t) r].span = x; });
            ch (roleId (r, "rate"), N + "Step Length", rateNames(), 3, true, [r, idx] (P& p, float x) { p.gen.role[(size_t) r].rate = idx (x); });
        }
        fl ("outGain", "Output", -36.0f, 12.0f, 0.0f, 0, "dB", false, [] (P& p, float x) { p.mix.outDb = x; });
        return v;
    }();
    return table;
}

inline const ParamDef* findParam (const juce::String& id)
{
    for (auto& p : paramTable()) if (p.id == id) return &p;
    return nullptr;
}

// the help key for a parameter: role parameters share one entry across the roles
inline juce::String helpKeyFor (const juce::String& id)
{
    for (int r = 0; r < bt::kRoles; ++r)
    {
        const juce::String pre = juce::String (bt::roleKey (r)) + "_";
        if (id.startsWith (pre)) return "role." + id.substring (pre.length());
    }
    return id;
}
} // namespace b34t
