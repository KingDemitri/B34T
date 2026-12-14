#pragma once
// The styles. Each style has sister styles; each sister has rules per kit role:
// a main pattern plus alternatives (weights), where variation may add hits, and how
// likely each hit is to drop, move a step or roll. Patterns are written in 4/4 and
// adapted to other meters beat by beat (see BtGen.h).
#include "BtCore.h"

namespace bt
{
enum FillType { FillToms = 0, FillSnareRoll, FillBreak, FillDrop, FillBlast };

struct RoleRules
{
    std::vector<RolePattern> pats;
    std::vector<float> w;
    AddMask adds;
    float drop = 0.0f, move = 0.0f, add = 0.0f, roll = 0.0f; // per-hit chances at full variation
    float late = 0.0f;                                         // push (+) or pull (-), in 1/16ths

    RoleRules& p (const char* s, float weight = 1.0f) { pats.push_back (parsePattern (s)); w.push_back (weight); return *this; }
    RoleRules& a (const char* s) { adds = parseAdds (s); return *this; }
    RoleRules& m (float d, float mv, float ad, float rl) { drop = d; move = mv; add = ad; roll = rl; return *this; }
    RoleRules& lt (float l) { late = l; return *this; }
    RoleRules& clear() { pats.clear(); w.clear(); adds = {}; return *this; }
};

struct Sister
{
    std::string name;
    float bpm = 140.0f, swing = 0.0f; // swing 0..1 (1 = triplet feel on the off 1/16s)
    bool halftime = false;            // the backbeat sits on beat 3 (decides how odd meters are mapped)
    FillType fill = FillToms;
    float trimDb = 0.0f;              // evens out loudness between styles (measured on the built-in kit)
    std::array<RoleRules, kRoles> r;
    RoleRules& operator[] (int role) { return r[(size_t) role]; }
};

struct Style
{
    std::string name;
    std::vector<Sister> sisters;
};

namespace detail
{
inline void defaultMutation (Sister& s)
{
    s[Kick].m (0.12f, 0.2f, 0.15f, 0.0f);
    s[Snare].m (0.0f, 0.0f, 0.25f, 0.04f);
    s[Hat].m (0.1f, 0.0f, 0.3f, 0.25f).a ("0101 0101 0101 0101");
    s[OpenHat].m (0.2f, 0.1f, 0.12f, 0.0f).a ("0010 0010 0010 0010");
    s[Perc].m (0.25f, 0.2f, 0.25f, 0.0f);
    s[Toms].m (0.2f, 0.1f, 0.1f, 0.0f);
    s[Cymbal].m (0.08f, 0.0f, 0.05f, 0.0f);
    s[Extra].m (0.0f, 0.0f, 0.08f, 0.0f);
}
inline Sister base (const char* name, float bpm, float swing, bool halftime, FillType fill)
{
    Sister s;
    s.name = name; s.bpm = bpm; s.swing = swing; s.halftime = halftime; s.fill = fill;
    detail::defaultMutation (s);
    return s;
}
} // namespace detail

inline const std::vector<Style>& styles()
{
    static const std::vector<Style> all = [] {
        using detail::base;
        std::vector<Style> v;

        // ============================================================ TRAP
        {
            Style st { "Trap", {} };
            Sister a = base ("Atlanta", 140, 0.0f, true, FillSnareRoll);
            a[Kick].p ("X... ...x ..x. .... | X.x. .... ..x. ..x.")
                .p ("X... ..x. ..x. .x.. | X... ...x .x.. ....", 0.6f)
                .p ("X..x .... ..x. .... | X... ..x. x... .x..", 0.5f)
                .a ("0002 0101 0020 1012").m (0.15f, 0.25f, 0.2f, 0.0f);
            a[Snare].p (".... .... X... .... | .... .... X... ....")
                .p (".... .... X... .... | .... .... X... ..g.", 0.5f)
                .a ("0000 0000 0000 0012");
            a[Hat].p ("x.x. x.x. x.x. x.x.")
                .p ("x.x. x.x. x.x. t.x.", 0.7f)
                .p ("xxxx x.x. xxr. x.x.", 0.5f)
                .p ("x.x. x.xx x.x. T.x.", 0.4f);
            a[OpenHat].p ("................").p (".... .... .... ..o.", 0.4f);
            a[Perc].p ("................").p (".... ..g. .... ....", 0.3f).a ("0002 0010 0002 0100");
            a[Extra].p (".... .... x... ....");
            st.sisters.push_back (a);

            Sister b = base ("Rage", 155, 0.0f, true, FillSnareRoll);
            b[Kick].p ("X..x ..x. ..x. x... | X..x ..x. .x.. x.x.")
                .p ("X..x .x.. ..x. .x.. | X... ..x. x..x ..x.", 0.6f)
                .a ("0102 0101 0102 0101").m (0.12f, 0.25f, 0.25f, 0.0f);
            b[Snare].p (".... .... X... .... | .... .... X... ....")
                .p (".... .... X... ..g. | .... .... X... .x..", 0.4f).a ("0000 0001 0000 0011");
            b[Hat].p ("xoxo xoxo xoxo xoxo").p ("xoxo xoxo xorr xoxo", 0.5f).p ("xoxo T.xo xoxo xoT.", 0.4f);
            b[OpenHat].p (".... .... .... ....").p ("..o. .... ..o. ....", 0.3f);
            b[Perc].p (".... .... .... ....").a ("0010 0010 0010 0110");
            b[Extra].p (".... .... x... ....");
            st.sisters.push_back (b);

            Sister c = base ("Memphis", 130, 0.0f, true, FillSnareRoll);
            c[Kick].p ("X... ..x. .... .x.. | X.x. ..x. .... ....")
                .p ("X... .... ..x. .x.. | X... ..x. ..x. ....", 0.6f).a ("0001 0010 0010 0101");
            c[Snare].p (".... .... X... .... | .... .... X... ....");
            c[Hat].p ("3: x.x x.x x.x x.x").p ("3: x.x xxx x.x x.x", 0.5f).p ("3: x.x x.x x.x xxx", 0.5f).a ("3: 010 010 010 010");
            c[Perc].p ("h..h ..h. ..h. h...").p ("h..h ..h. h... h.h.", 0.5f).m (0.15f, 0.1f, 0.15f, 0.0f).a ("0101 0010 0101 0010");
            c[Extra].p (".... .... x... ....");
            st.sisters.push_back (c);
            v.push_back (st);
        }

        // ============================================================ UK DRILL
        {
            Style st { "UK Drill", {} };
            Sister a = base ("UK Drill", 142, 0.0f, true, FillSnareRoll);
            a[Kick].p ("X... .... ..x. .... | ..x. ..x. .... x...")
                .p ("X... ...x .... .... | x... ..x. ...x ....", 0.6f)
                .p ("X..x .... .... ..x. | ..x. .... ..x. ....", 0.5f)
                .a ("0101 0102 0101 0201").m (0.15f, 0.3f, 0.15f, 0.0f);
            a[Snare].p (".... .... X... .... | .... .... X... ..x.")
                .p (".... .... X... ...g | ...g .... X... ..x.", 0.6f)
                .p (".... .... X..g .... | .... ..x. X... ....", 0.4f)
                .a ("0000 0001 0010 0011").m (0.0f, 0.0f, 0.3f, 0.0f);
            a[Hat].p ("x..x ..x. x..x ..x.")
                .p ("x..x ..x. x..x t...", 0.6f)
                .p ("x..x ..x. xr.x ..x.", 0.4f)
                .m (0.1f, 0.1f, 0.25f, 0.3f).a ("0101 1001 0101 1001");
            a[OpenHat].p ("................").p (".... .... .... ..o.", 0.3f);
            a[Perc].p (".... ..g. .... .... | .... g... ..g. ....").m (0.2f, 0.2f, 0.2f, 0.0f).a ("0010 0101 0010 0101");
            a[Extra].p (".... .... x... ....");
            st.sisters.push_back (a);

            Sister b = a; // NY drill: more triplet hats, busier snares
            b.name = "NY Drill"; b.bpm = 144;
            b[Hat].clear().p ("3: x.x xxx x.x x.x").p ("3: x.x x.x xxx x.x", 0.6f).p ("x..x ..x. x..x ..x.", 0.4f)
                .m (0.1f, 0.0f, 0.2f, 0.25f).a ("3: 010 010 011 010");
            b[Snare].clear().p (".... .... X... .... | .... .... X... .x.x")
                .p (".... .... X... ..g. | ..g. .... X... .x..", 0.6f).a ("0000 0001 0001 0111").m (0.0f, 0.0f, 0.3f, 0.0f);
            st.sisters.push_back (b);

            Sister c = a; // jerk: faster, bouncier, chopped, more stutter
            c.name = "Jerk"; c.bpm = 154;
            c[Kick].clear().p ("X..x ..x. ..x. x..x | ..x. x..x ..x. ....")
                .p ("X..x ..x. .... x... | X..x ..x. x..x ....", 0.6f)
                .a ("0101 0101 0101 0101").m (0.15f, 0.3f, 0.25f, 0.15f);
            c[Snare].clear().p (".... .... X... .... | .... .... X..r ....")
                .p (".... .... X... ..g. | .... ..r. X... ....", 0.5f).a ("0001 0010 0011 0101").m (0.0f, 0.1f, 0.3f, 0.2f);
            c[Hat].clear().p ("xoxo xoxo xoxo xoxo").p ("xoxr xoxo xoT. xoxo", 0.6f).p ("x.Tx oxo. xoxr .oxo", 0.4f).m (0.15f, 0.0f, 0.25f, 0.35f);
            c[Extra].clear().p (".... .... x... ..x.").p (".... .... x... ....", 0.6f);
            st.sisters.push_back (c);
            v.push_back (st);
        }

        // ============================================================ GRIME
        {
            Style st { "Grime", {} };
            Sister a = base ("Eski", 140, 0.0f, true, FillDrop);
            a[Kick].p ("X... .... ..x. .... | X..x .... .... ..x.")
                .p ("X... ..x. .... .... | X... .... ..x. .x..", 0.6f).a ("0001 0010 0010 0101");
            a[Snare].p (".... .... X... .... | .... .... X... ....");
            a[Hat].p ("x... x... x... x...").p ("x.x. x... x.x. x.x.", 0.6f).p ("x... x..x x... x.r.", 0.4f).m (0.15f, 0.0f, 0.2f, 0.15f);
            a[Perc].p ("..g. ...g ..g. ....").p ("..g. .g.. ...g ..g.", 0.5f).a ("0101 0101 0101 0101");
            a[Extra].p (".... .... x... ....");
            st.sisters.push_back (a);

            Sister b = base ("Skippy", 140, 0.15f, false, FillDrop);
            b[Kick].p ("X... ...x ..x. .... | X... .x.. ..x. ..x.")
                .p ("X... ..x. ...x .... | X..x .... ..x. ....", 0.6f).a ("0102 0101 0102 0101").m (0.12f, 0.25f, 0.2f, 0.0f);
            b[Snare].p (".... X... .... X...").a ("0000 0001 0000 0011");
            b[Hat].p ("..x. ..x. ..x. ..x.").p (".gx. .gx. .gx. ..xg", 0.6f);
            b[Perc].p (".... .... .... ..g.").a ("0010 0101 0010 0101");
            b[Extra].p (".... x... .... x...");
            st.sisters.push_back (b);
            v.push_back (st);
        }

        // ============================================================ UK GARAGE
        {
            Style st { "UK Garage", {} };
            Sister a = base ("2-Step", 132, 0.55f, false, FillDrop);
            a[Kick].p ("X... .... ..x. .... | X... ...x .x.. ....")
                .p ("X... ..x. .... .x.. | X... .... ..x. ..x.", 0.6f).a ("0102 0010 0101 0010").m (0.1f, 0.25f, 0.15f, 0.0f);
            a[Snare].p (".... X... .... X...").a ("0001 0010 0001 0011").m (0.0f, 0.0f, 0.3f, 0.0f);
            a[Hat].p ("xgxg xgxg xgxg xgxg").p ("xgxx xgxg xgxx xgxg", 0.6f).m (0.15f, 0.0f, 0.2f, 0.12f).a ("1111 1111 1111 1111");
            a[OpenHat].p ("..o. ..o. ..o. ..o.");
            a[Perc].p (".... ..g. .... g...").p ("..g. .... ...g ..g.", 0.5f).a ("0101 0101 0101 0101");
            a[Extra].p (".... x... .... x...");
            st.sisters.push_back (a);

            Sister b = a;
            b.name = "4x4"; b.bpm = 130;
            b[Kick].clear().p ("X... X... X... X...").m (0.0f, 0.0f, 0.12f, 0.0f).a ("0001 0000 0001 0010");
            st.sisters.push_back (b);

            Sister c = a;
            c.name = "Speed Garage"; c.bpm = 135; c.swing = 0.35f;
            c[Kick].clear().p ("X... X... X... X...").m (0.0f, 0.0f, 0.1f, 0.0f).a ("0000 0000 0000 0012");
            c[Snare].clear().p (".... X... .... X...").p (".... X... .... X.r.", 0.4f).a ("0001 0000 0001 0011");
            c[Hat].clear().p ("xoxo xoxo xoxo xoxo").p ("xoxo xoxo xoxo xorr", 0.4f).m (0.1f, 0.0f, 0.15f, 0.15f);
            c[Perc].clear().p (".... .... .... ....").p ("..h. .... ..h. ....", 0.4f).a ("0010 0010 0010 0010");
            st.sisters.push_back (c);
            v.push_back (st);
        }

        // ============================================================ JUNGLE
        {
            Style st { "Jungle", {} };
            Sister a = base ("Amen", 170, 0.12f, false, FillBreak);
            a[Kick].p ("X.x. .... ..xx .... | X.x. .... ..x. ....")
                .p ("X.x. .... ..x. .x.. | ..x. .... X.x. ....", 0.6f).a ("0101 0010 0101 0110").m (0.15f, 0.2f, 0.2f, 0.0f);
            a[Snare].p (".... X..o .o.. X..o | .... X..o .o.. X..o")
                .p (".... X..o .o.. X... | .o.. X... .ooo X..o", 0.6f)
                .a ("0101 0110 1101 0111").m (0.2f, 0.25f, 0.35f, 0.1f);
            a[Hat].p ("x.x. x.x. x.x. x.x.").p ("x.x. x.xx x.x. x.x.", 0.4f).m (0.1f, 0.0f, 0.2f, 0.08f).a ("0101 0101 0101 0101");
            a[OpenHat].p ("................").p (".... .... .... ..o.", 0.3f);
            st.sisters.push_back (a);

            Sister b = base ("Ragga", 165, 0.1f, false, FillBreak);
            b[Kick].p ("X... .... ..X. .... | X... .... ..X. ..x.")
                .p ("X... .... ..X. .x.. | X.x. .... ..X. ....", 0.5f).a ("0101 0010 0101 0010");
            b[Snare].p (".... X... .... X... | .... X..g .g.. X...")
                .p (".... X..g .... X..g | .... X... .g.. X.g.", 0.6f).a ("0001 0011 0101 0011").m (0.1f, 0.15f, 0.3f, 0.08f);
            b[Hat].p ("xgxg xgxg xgxg xgxg").p ("x.xg x.xg xgxg x.x.", 0.6f);
            b[Perc].p ("..h. ..h. ..h. ..h.").p ("..h. .... ..h. .h..", 0.5f).m (0.2f, 0.1f, 0.1f, 0.0f);
            b[Extra].p (".... .... .... ....").p (".... x... .... ....", 0.3f);
            st.sisters.push_back (b);

            Sister c = base ("Rollers", 174, 0.08f, false, FillBreak);
            c[Kick].p ("X... .... ..x. .... | X... ..x. ..x. ....")
                .p ("X... .... ..x. ...x | X... .... ..x. ....", 0.6f).a ("0001 0010 0101 0010").m (0.1f, 0.15f, 0.15f, 0.0f);
            c[Snare].p (".... X... .... X...").a ("0001 0010 0001 0011").m (0.0f, 0.0f, 0.25f, 0.05f);
            c[Hat].p ("xgxg xgxg xgxg xgxg").p ("xgxg xgxx xgxg xgxg", 0.5f);
            c[OpenHat].p ("..o. ..o. ..o. ..o.").p ("................", 0.6f);
            st.sisters.push_back (c);
            v.push_back (st);
        }

        // ============================================================ GQOM
        {
            Style st { "Gqom", {} };
            Sister a = base ("Classic", 124, 0.0f, false, FillDrop);
            a[Kick].p ("X..x ..x. ..x. .... | ...x ..x. ..x. .x..")
                .p ("X..x ..x. .... x... | ...x ..x. ..x. ..x.", 0.6f).a ("0101 0010 0101 0101").m (0.12f, 0.2f, 0.15f, 0.0f);
            a[Snare].p ("................").p (".... .... .... x...", 0.4f).a ("0001 0000 0001 0010");
            a[Hat].p (".x.x .x.x .x.x .x.x").p (".x.x .x.x .xxx .x.x", 0.5f).m (0.2f, 0.0f, 0.2f, 0.1f);
            a[Perc].p ("h..h ..h. ..h. h.h.").p ("h..h ..h. h... ..h.", 0.6f).m (0.15f, 0.15f, 0.2f, 0.0f).a ("1010 1001 0101 1010");
            a[Toms].p ("..l. .l.. l..m ..l.").p ("..l. .l.. ...m .l..", 0.6f).m (0.2f, 0.2f, 0.15f, 0.0f).a ("0101 0010 0101 0010");
            a[Extra].p (".... .... .... x...").p (".... x... .... x...", 0.4f);
            st.sisters.push_back (a);

            Sister b = a;
            b.name = "Sgubhu"; b.bpm = 120; b.swing = 0.35f;
            b[Kick].clear().p ("X..x ..x. X..x ..x.").p ("X..x ..x. X..x .x..", 0.5f).a ("0101 0010 0101 0010").m (0.1f, 0.15f, 0.15f, 0.0f);
            b[Hat].clear().p ("xgxg xgxg xgxg xgxg").p ("xgxx xgxg xgxx xgxg", 0.5f);
            b[Extra].clear().p (".... x... .... x...");
            st.sisters.push_back (b);

            Sister c = base ("3-Step", 122, 0.0f, false, FillDrop);
            c[Kick].p ("3: X.. .x. .x. ...").p ("3: X.. .x. .x. .x.", 0.5f).a ("3: 001 010 010 011").m (0.1f, 0.15f, 0.15f, 0.0f);
            c[Snare].p ("3: ... X.. ... X..").a ("3: 001 000 001 001");
            c[Hat].p ("3: .x. .x. .xx .x.").p ("3: .xx .x. .xx .x.", 0.5f).a ("3: 011 011 011 011");
            c[Perc].p ("3: h.h ..h .h. h..").p ("3: h.h ..h h.. .h.", 0.5f).a ("3: 101 011 101 011");
            c[Toms].p ("3: ... ..l ... .l.").a ("3: 001 001 010 011");
            st.sisters.push_back (c);
            v.push_back (st);
        }

        // ============================================================ HALFTIME
        {
            Style st { "Halftime", {} };
            Sister a = base ("Halftime", 172, 0.0f, true, FillBreak);
            a[Kick].p ("X... .... .... .... | X... ..x. .... ..x.")
                .p ("X... ..x. .... .... | X... .... ..x. .x..", 0.6f).a ("0001 0010 0001 0101").m (0.1f, 0.2f, 0.15f, 0.0f);
            a[Snare].p (".... .... X... .... | .... .... X... ....").a ("0000 0010 0000 0101");
            a[Hat].p ("x.x. x.x. x.x. x.x.").p ("x.x. x.xx x.x. x.r.", 0.5f);
            a[Perc].p (".... ...g .... .... | .... .... .... .g..").a ("0001 0010 0001 0010");
            st.sisters.push_back (a);

            Sister b = base ("Halfstep", 170, 0.0f, true, FillDrop);
            b[Kick].p ("X... .... .... .... | X... .... .... ..x.").p ("X... .... .... .... | .... .... .... ..x.", 0.4f)
                .a ("0000 0010 0000 0001").m (0.05f, 0.15f, 0.1f, 0.0f);
            b[Snare].p (".... .... X... .... | .... .... X... ....");
            b[Hat].p ("..x. .... ..x. ....").p ("..x. ..x. ..x. ....", 0.5f).m (0.15f, 0.0f, 0.15f, 0.1f).a ("0010 0010 0010 0010");
            b[Perc].p (".... ...g .... ....").a ("0001 0001 0001 0011");
            st.sisters.push_back (b);

            Sister c = base ("Neuro Halftime", 174, 0.0f, true, FillBreak);
            c[Kick].p ("X... ..x. ..x. .x.. | X..x ..x. .... x.x.")
                .p ("X..x .... ..x. .x.. | X... ..x. ..x. ..x.", 0.6f).a ("0101 0101 0101 0101").m (0.15f, 0.25f, 0.25f, 0.05f);
            c[Snare].p (".... .... X... .... | .... .... X... ..g.").a ("0001 0011 0001 0111").m (0.0f, 0.0f, 0.3f, 0.1f);
            c[Hat].p ("xgxg xgxg xgxg xgxg").p ("xgxg xgr. xgxg xgT.", 0.5f);
            c[Perc].p (".... ..g. .... g...").a ("0101 0101 0101 0101");
            st.sisters.push_back (c);
            v.push_back (st);
        }

        // ============================================================ METAL
        {
            Style st { "Metal", {} };
            Sister a = base ("Blast", 200, 0.0f, false, FillBlast);
            a[Kick].p ("x.x. x.x. x.x. x.x.").m (0.0f, 0.0f, 0.05f, 0.0f);
            a[Snare].p (".x.x .x.x .x.x .x.x").m (0.0f, 0.0f, 0.0f, 0.0f);
            a[Cymbal].p ("x.x. x.x. x.x. x.x.").p ("H.x. x.x. x.x. x.x.", 0.3f).m (0.0f, 0.0f, 0.0f, 0.0f);
            st.sisters.push_back (a);

            Sister b = base ("Double Kick", 160, 0.0f, false, FillToms);
            b[Kick].p ("xxxx xxxx xxxx xxxx").p ("xxxx xxxx xxxx x.x.", 0.4f).m (0.02f, 0.0f, 0.0f, 0.0f);
            b[Snare].p (".... X... .... X...").a ("0000 0000 0000 0010");
            b[Cymbal].p ("x.x. x.x. x.x. x.x.").p ("x... x... x... x...", 0.5f);
            st.sisters.push_back (b);

            Sister c = base ("Breakdown", 140, 0.0f, true, FillToms);
            c[Kick].p ("X.xX ..x. X.x. .x.. | X..x .x.. X.x. ..xx")
                .p ("X..X ..x. X... .x.x | X.x. .x.. X..x .x..", 0.6f).a ("0101 0101 0101 0101").m (0.05f, 0.1f, 0.15f, 0.0f);
            c[Snare].p (".... .... X... .... | .... .... X... ....");
            c[Cymbal].p ("l... l... l... l...").p ("H... l... l... l...", 0.4f).m (0.0f, 0.0f, 0.0f, 0.0f);
            st.sisters.push_back (c);
            v.push_back (st);
        }
        // loudness: every sister style plays at about -21 dB RMS on the built-in kit (render tool, 16 bars, variation 50%)
        auto trim = [&v] (const char* style, const char* sister, float db)
        {
            for (auto& st : v)
                if (st.name == style)
                    for (auto& si : st.sisters) if (si.name == sister) si.trimDb = db;
        };
        trim ("Trap", "Atlanta", 0.3f);
        trim ("Trap", "Rage", -1.0f);
        trim ("Trap", "Memphis", 1.5f);
        trim ("UK Drill", "UK Drill", 1.9f);
        trim ("UK Drill", "NY Drill", 1.8f);
        trim ("UK Drill", "Jerk", -0.5f);
        trim ("Grime", "Eski", 2.0f);
        trim ("Grime", "Skippy", 0.8f);
        trim ("UK Garage", "2-Step", 1.5f);
        trim ("UK Garage", "4x4", -1.0f);
        trim ("UK Garage", "Speed Garage", -1.1f);
        trim ("Jungle", "Amen", -0.6f);
        trim ("Jungle", "Ragga", -0.5f);
        trim ("Jungle", "Rollers", 0.2f);
        trim ("Gqom", "Classic", 0.4f);
        trim ("Gqom", "Sgubhu", -1.1f);
        trim ("Gqom", "3-Step", 1.1f);
        trim ("Halftime", "Halftime", 1.5f);
        trim ("Halftime", "Halfstep", 3.2f);
        trim ("Halftime", "Neuro Halftime", -1.1f);
        trim ("Metal", "Blast", -3.8f);
        trim ("Metal", "Double Kick", -4.5f);
        trim ("Metal", "Breakdown", -2.5f);
        return v;
    }();
    return all;
}

inline int numStyles() { return (int) styles().size(); }
inline const Style& styleAt (int i) { return styles()[(size_t) std::clamp (i, 0, numStyles() - 1)]; }
inline const Sister& sisterAt (int style, int sister)
{
    const auto& s = styleAt (style);
    return s.sisters[(size_t) std::clamp (sister, 0, (int) s.sisters.size() - 1)];
}
constexpr int kMaxSisters = 4;
} // namespace bt
