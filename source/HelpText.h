#pragma once
// Plain-words hover help for every control (shown when the ? button is on).
#include <juce_core/juce_core.h>
#include "Params.h"
#include <map>

namespace bthelp
{
inline const std::map<juce::String, juce::String>& table()
{
    static const std::map<juce::String, juce::String> t = {
        // groove
        { "style", "The genre B34T writes drums in. Each style has sister styles (the buttons below). Picking one also sets its usual tempo and swing." },
        { "sister", "The sister style: a related groove within the genre (e.g. Amen, Ragga and Rollers in Jungle)." },
        { "seed", "The number every random choice starts from. The same seed always plays the same drums, so a groove you like comes back. Mutate picks a new one." },
        { "variation", "How much the groove changes from bar to bar. 0: the pattern repeats exactly. 50: about 60-75% of hits stay put each bar (like the tracks it was measured on). 100: loose and restless. Accents (the backbeat) never move." },
        { "busy", "Fewer or more notes. Below the middle drops the softer hits; above it lets variation add ghost notes, extra kicks and hats where the style allows." },
        { "fills", "How often a fill (tom run, snare or hat roll, chopped break or a gap, depending on the style) ends a phrase, and how often a crash opens the next one." },
        { "swing", "Delays the off 1/16 notes. 100% is a full triplet shuffle. UK garage sits around 55%." },
        { "humanize", "Small random timing and loudness differences, like a drummer. 0 is machine-tight." },
        { "phrase", "How many bars make a phrase. Fills land on the last bar of a phrase." },
        // clock
        { "sync", "Host: B34T follows FL Studio's transport and tempo (it plays when the song plays). Free: it runs on its own clock and tempo; press Play." },
        { "play", "Free mode only: starts and stops B34T's own clock (from the first bar)." },
        { "bpm", "The tempo in Free mode. In Host mode the tempo comes from FL Studio." },
        { "sigNumA", "Beats per bar of the starting time signature (the top number). Any number from 1 to 64." },
        { "sigDenA", "The note value of the starting time signature (the bottom number). 4 and 8 are the usual ones; anything else (5, 7, 3...) squeezes or stretches the whole bar, for 'irrational' meters." },
        { "abOn", "Switches between two time signatures: A for a number of bars, then B for a number of bars, then back to A, over and over." },
        { "sigNumB", "Beats per bar of time signature B." },
        { "sigDenB", "Note value of time signature B." },
        { "barsA", "How many bars of A play before switching to B." },
        { "barsB", "How many bars of B play before switching back to A." },
        { "bpmB", "Free mode: B's own tempo." },
        { "speedB", "Host mode: how much faster or slower B plays than FL's tempo (a plugin can't change FL's tempo, so B is a speed: 1.5x = 50% faster)." },
        { "outGain", "The level of the main output (and of every role's own output)." },
        // roles (shared)
        { "role.level", "This role's level." },
        { "role.pan", "Places this role left or right." },
        { "role.tune", "Tunes this role up or down in semitones (samples play faster or slower)." },
        { "role.decay", "How long this role rings. Below 100% cuts samples short with a fade; above it lengthens the built-in sounds." },
        { "role.vary", "This role's share of the Variation. 0 locks it; 200% lets it move twice as much as the rest." },
        { "role.mute", "Mutes this role." },
        { "role.solo", "Plays only the soloed roles." },
        { "role.out", "Main: this role plays through the main output. Own: through its own output (enable the outputs in FL's plugin wrapper, then route each to a mixer track). If the output isn't enabled it stays on the main one." },
        { "role.pick", "With several sounds loaded: Varied plays the first sound and lets variation swap in others now and then; Cycle goes through them in order; Random picks one every hit; First always plays the first." },
        { "role.poly", "Style: the role follows the style. Polyrhythm: it plays its own Euclidean pattern, Steps spread over the bar (or over Span beats), e.g. 5 hats against the 4 beats. Polymeter: its steps keep a fixed length (Step Length), so a 5- or 7-step pattern drifts against the bar." },
        { "role.steps", "Own cycle: how many steps the cycle has." },
        { "role.hits", "Own cycle: how many of the steps play, spread as evenly as possible (Euclidean)." },
        { "role.rot", "Own cycle: turns the pattern so it starts on a different step." },
        { "role.span", "Polyrhythm: how many beats the steps are spread over. 0 = one bar, whatever the time signature." },
        { "role.rate", "Polymeter: the length of one step." },
        // ui
        { "ui.logo", "B34T options: help tips, window size, the B34T folder (presets, MIDI, settings)." },
        { "ui.preset", "Presets by style: each style and sister style, plus experiments in odd meters and polyrhythms. Presets set the groove and leave your kit (sounds, levels, tuning) alone." },
        { "ui.prev", "Previous preset." },
        { "ui.next", "Next preset." },
        { "ui.save", "Saves everything (groove, kit levels, edited patterns and which sound files are loaded) as your own preset." },
        { "ui.undo", "Undo (Ctrl+Z)" },
        { "ui.redo", "Redo (Ctrl+Shift+Z)" },
        { "ui.help", "Turns these help tips on and off." },
        { "ui.mutate", "A new seed: new variations of the same style. Undo brings the last one back." },
        { "ui.randAll", "Randomizes everything except your loaded sounds and kit levels: style, sister style, seed, variation, swing, sometimes an odd meter, an A-B switch or a role on its own cycle." },
        { "ui.midi", "Drag this onto FL's playlist, a pattern or the piano roll to get the drums as MIDI (General MIDI drum notes, FPC-ready). Click for the length and to save the file." },
        { "ui.sister", "Sister styles of this genre." },
        { "ui.groups", "How the bar is grouped, in beats of the bottom number, e.g. 3+2+2 or 2+2+3 for 7/8. Empty = automatic. It must add up to the top number." },
        { "ui.view", "Pattern: the role's base pattern over two bars of 4/4, which you can edit. Playing: what's actually playing this bar, with variations, fills and odd meters." },
        { "ui.grid", "Click a step to add or remove a hit; Shift+click for an accent (accents never vary). Right-click for ghost/soft/accent, rolls, flams, tones (toms high/mid/low, perc cowbell/shaker/clave, crash/china) and the grid (1/16, triplets, 1/32). Editing a role turns it into your own pattern; 'Back to style' undoes that." },
        { "ui.role", "Click to show this role's settings below. Drop sounds (or a folder) here to replace the built-in sound. With several sounds, Pick decides which one plays." },
        { "ui.load", "Loads sound files (or a folder) into the selected role. Up to 32 per role." },
        { "ui.clear", "Removes the selected role's sounds: it goes back to the built-in sound." },
        { "ui.backToStyle", "Forgets your edits to this role's pattern: it follows the style again." },
        { "ui.audition", "Plays this role's sound once." },
    };
    return t;
}

inline juce::String helpFor (const juce::String& paramOrUiId)
{
    const auto& t = table();
    auto it = t.find (b34t::helpKeyFor (paramOrUiId));
    return it != t.end() ? it->second : juce::String();
}
} // namespace bthelp
