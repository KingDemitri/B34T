// Headless tests: drive the real processor and editor the way a host does.
// Test sounds are synthesized here (no audio files in the repo).
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <thread>
#include <set>
#if JUCE_LINUX
#include <X11/Xlib.h>
#endif

using namespace juce;

static int failures = 0;
#define CHECK(cond, msg) do { if (! (cond)) { ++failures; std::cout << "FAIL: " << msg << "  (" #cond ")" << std::endl; } else std::cout << "ok: " << msg << std::endl; } while (0)

struct FakeHead : AudioPlayHead
{
    double bpm = 140.0, ppq = 0.0; bool playing = true;
    Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p; p.setBpm (bpm); p.setPpqPosition (ppq); p.setIsPlaying (playing);
        return p;
    }
};

static std::unique_ptr<BtProcessor> make (double sr = 48000, int block = 512)
{
    auto p = std::make_unique<BtProcessor>();
    p->setPlayConfigDetails (0, 2, sr, block);
    p->prepareToPlay (sr, block);
    return p;
}

static void pump (int ms)
{
    const auto end = juce::Time::getMillisecondCounter() + (uint32) ms;
    while (juce::Time::getMillisecondCounter() < end) MessageManager::getInstance()->runDispatchLoopUntil (10);
}

static void saveShot (Component& c, const File& f, float scale = 1.0f)
{
    auto img = c.createComponentSnapshot (c.getLocalBounds(), true, scale);
    f.deleteFile();
    FileOutputStream os (f);
    PNGImageFormat().writeImageToStream (img, os);
}

struct Stats { double peak = 0, rms = 0, endQ = 0; bool finite = true; int hits = 0; std::vector<float> mono; };

// plays the host transport for 'quarters' quarter notes (then 'tail' seconds stopped)
static Stats playHost (BtProcessor& p, FakeHead& head, double quarters, double bpm, double tail = 0.0, double sr = 48000, int block = 512, bool keep = false)
{
    Stats st;
    p.setPlayHead (&head);
    head.bpm = bpm; head.ppq = 0.0; head.playing = true;
    AudioBuffer<float> buf (2, block);
    double sum = 0; long long cnt = 0;
    int flash0 = 0;
    for (auto& f : p.roleFlash) flash0 += f.load();
    const double qpb = bpm / 60.0 / sr * block;
    const int tailBlocks = (int) (tail * sr / block);
    for (int b = 0;; ++b)
    {
        if (head.ppq >= quarters) { head.playing = false; }
        if (! head.playing && b > (int) (quarters / qpb) + tailBlocks) break;
        MidiBuffer m;
        buf.clear();
        p.processBlock (buf, m);
        for (int i = 0; i < block; ++i)
        {
            const float l = buf.getSample (0, i), r = buf.getSample (1, i);
            if (! std::isfinite (l) || ! std::isfinite (r)) st.finite = false;
            st.peak = std::max (st.peak, (double) std::max (std::abs (l), std::abs (r)));
            sum += 0.5 * ((double) l * l + (double) r * r); ++cnt;
            if (keep) st.mono.push_back (0.5f * (l + r));
        }
        if (head.playing) { head.ppq += qpb; st.endQ = head.ppq; }
    }
    int flash1 = 0;
    for (auto& f : p.roleFlash) flash1 += f.load();
    st.hits = flash1 - flash0;
    st.rms = std::sqrt (sum / std::max (1LL, cnt));
    p.setPlayHead (nullptr);
    return st;
}

static double db (double x) { return 20.0 * std::log10 (std::max (x, 1e-9)); }

static File writeTestWav (const String& name, double freq, double seconds)
{
    auto f = File::getSpecialLocation (File::tempDirectory).getChildFile ("b34t_test").getChildFile (name + ".wav");
    f.getParentDirectory().createDirectory();
    f.deleteFile();
    AudioBuffer<float> b (1, (int) (44100 * seconds));
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        const double t = i / 44100.0;
        b.setSample (0, i, (float) (0.6 * std::sin (2 * MathConstants<double>::pi * freq * t) * std::exp (-t / 0.08)));
    }
    std::unique_ptr<OutputStream> os (new FileOutputStream (f));
    WavAudioFormat wav;
    auto w = wav.createWriterFor (os, AudioFormatWriterOptions().withSampleRate (44100).withNumChannels (1).withBitsPerSample (24));
    if (w != nullptr) w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
    return f;
}

// ---------------------------------------------------------------- tests
static void testHelpCoverage()
{
    int missing = 0;
    for (auto& d : b34t::paramTable())
        if (bthelp::helpFor (d.id).isEmpty()) { ++missing; std::cout << "  no help: " << d.id << std::endl; }
    CHECK (missing == 0, "every parameter has help text");
    for (auto* k : { "ui.logo", "ui.preset", "ui.undo", "ui.redo", "ui.midi", "ui.grid", "ui.role", "ui.groups", "ui.randAll", "ui.mutate", "ui.view" })
        if (bthelp::helpFor (k).isEmpty()) { ++missing; std::cout << "  no help: " << k << std::endl; }
    CHECK (missing == 0, "every UI control has help text");
}

static void testGenerator()
{
    using namespace bt;
    GenSettings g;
    g.style = 0; g.seed = 5;
    TimeSpec ts;
    auto a = std::make_unique<BarHits>(), b = std::make_unique<BarHits>();
    Generator::generate (g, barByIndex (ts, 3), *a);
    Generator::generate (g, barByIndex (ts, 3), *b);
    bool same = true;
    for (int r = 0; r < kRoles; ++r)
    {
        same &= a->role[(size_t) r].n == b->role[(size_t) r].n;
        for (int i = 0; same && i < a->role[(size_t) r].n; ++i) same &= std::abs (a->role[(size_t) r].h[(size_t) i].t - b->role[(size_t) r].h[(size_t) i].t) < 1e-12;
    }
    CHECK (same, "a bar is the same every time it's generated (same seed and bar)");

    // variation 0, no fills, no humanize: bars repeat exactly every two bars
    g.variation = 0; g.fills = 0; g.humanize = 0;
    auto sig = [&] (int bar)
    {
        std::set<std::pair<int, int>> s;
        Generator::generate (g, barByIndex (ts, bar), *a);
        for (int r = 0; r < kRoles; ++r)
            for (int i = 0; i < a->role[(size_t) r].n; ++i) s.insert ({ r, (int) std::lround (a->role[(size_t) r].h[(size_t) i].t * 96) });
        return s;
    };
    bool rep = true;
    for (int bar = 2; bar < 16; ++bar) rep &= sig (bar) == sig (bar - 2);
    CHECK (rep, "Variation 0: the groove repeats exactly");
    g.variation = 0.6f; g.fills = 0.5f; g.humanize = 0.2f;
    int exact = 0;
    for (int bar = 2; bar < 34; ++bar) exact += sig (bar) == sig (bar - 2) ? 1 : 0;
    CHECK (exact <= 3, "Variation 60%: bars almost never repeat exactly (" + String (exact) + " of 32)");

    // accents never move: the trap snare on beat 3
    g.style = 0; g.sister = 0; g.variation = 1.0f; g.fills = 0;
    bool snare = true;
    for (int bar = 0; bar < 16; ++bar)
    {
        Generator::generate (g, barByIndex (ts, bar), *a);
        snare &= a->role[Snare].near (2.0, 0.03);
    }
    CHECK (snare, "Variation 100%: the backbeat (an accent) stays on beat 3 in every bar");

    // meters
    Meter m; m.num = 7; m.den = 8;
    CHECK (std::abs (layoutBar (m).length() - 3.5) < 1e-9, "7/8 is 3.5 quarters long");
    m.num = 13; m.den = 5;
    CHECK (std::abs (layoutBar (m).length() - 13 * 0.8) < 1e-9, "13/5 is 13 fifth-notes long (10.4 quarters)");
    m.num = 7; m.den = 8;
    CHECK (parseGroups ("2+2+3", m) && layoutBar (m).n == 3 && std::abs (layoutBar (m).len[2] - 1.5) < 1e-9, "7/8 grouped 2+2+3 gives three cells, the last a dotted quarter");
    CHECK (! parseGroups ("3+3", m), "a grouping that doesn't add up is refused");

    // A/B
    TimeSpec ab;
    ab.ab = true; ab.b.num = 3; ab.b.den = 4; ab.barsA = 2; ab.barsB = 1; ab.speedB = 1.5;
    const auto b0 = barByIndex (ab, 2), b1 = barByIndex (ab, 3);
    CHECK (b0.isB && ! b1.isB && std::abs (b0.hostStart - 8.0) < 1e-9 && std::abs (b0.hostLen - 2.0) < 1e-9 && std::abs (b1.hostStart - 10.0) < 1e-9,
           "A-B: two bars of 4/4, one bar of 3/4 at 1.5x speed (2 clock quarters), then A again");
    CHECK (barIndexAt (ab, 9.0) == 2 && barIndexAt (ab, 10.5) == 3, "A-B: positions map to the right bars");

    // polyrhythm: 5 hats per bar
    GenSettings pg;
    pg.style = 1; pg.variation = 0; pg.fills = 0;
    pg.role[Hat].poly = PolyRhythm; pg.role[Hat].steps = 5; pg.role[Hat].hits = 5;
    Generator::generate (pg, barByIndex (ts, 1), *a);
    CHECK (a->role[Hat].n == 5 && std::abs (a->role[Hat].h[1].t - 0.8) < 0.02, "polyrhythm: 5 hats evenly over a 4/4 bar");
    pg.role[Hat].poly = PolyMeter; pg.role[Hat].steps = 5; pg.role[Hat].hits = 2; pg.role[Hat].rate = 3;
    int total = 0;
    for (int bar = 0; bar < 5; ++bar) { Generator::generate (pg, barByIndex (ts, bar), *a); total += a->role[Hat].n; }
    CHECK (total == 32, "polymeter: 2 of 5 sixteenths drift through 5 bars (80 sixteenths = 16 cycles = 32 hits)");
}

static void testPlaysEveryPreset()
{
    auto p = make();
    FakeHead head;
    const auto& fp = BtProcessor::factoryPresets();
    int bad = 0, silent = 0;
    double lo = 0, hi = -100;
    for (int i = 0; i < (int) fp.size(); ++i)
    {
        p->applyFactoryPreset (i);
        const double bpm = p->getParam ("bpm");
        const auto st = playHost (*p, head, 16.0, bpm, 1.0, 48000, 512, true); // 1 s of tail between presets
        const double r = db (st.rms);
        if (st.peak > 1.0)
        {
            size_t at = 0;
            for (size_t k = 0; k < st.mono.size(); ++k) if (std::abs (st.mono[k]) > std::abs (st.mono[at])) at = k;
            std::cout << "  peak at sample " << at << " (" << at / 48000.0 * bpm / 60.0 << " quarters), mono " << st.mono[at] << std::endl;
        }
        lo = std::min (lo, r); hi = std::max (hi, r);
        if (! st.finite || st.peak > 1.0) { ++bad; std::cout << "  " << fp[(size_t) i].name << ": peak " << db (st.peak) << " dB" << std::endl; }
        if (st.hits < 8) { ++silent; std::cout << "  " << fp[(size_t) i].name << ": only " << st.hits << " hits" << std::endl; }
    }
    CHECK (bad == 0, "every factory preset stays finite and under 0 dBFS (built-in kit)");
    CHECK (silent == 0, "every factory preset plays");
    std::cout << "  preset RMS range " << lo << " .. " << hi << " dB" << std::endl;
}

static void testTransport()
{
    auto p = make();
    FakeHead head;
    p->applyFactoryPreset (0);
    p->setParam ("variation", 0); p->setParam ("fills", 0); p->setParam ("humanize", 0);
    // what the plugin plays is what the MIDI export writes
    const auto st = playHost (*p, head, 16.0, 140.0, 0.0, 48000, 128);
    const auto ps = p->snapshotParams();
    const auto all = bt::renderHits (p->genSettingsFor (ps), p->timeSpecFor (ps), 6);
    std::vector<bt::TimedHit> hits;
    for (auto& h : all) if (h.q < st.endQ - 1e-9) hits.push_back (h);
    CHECK (st.hits == (int) hits.size(), "the plugin plays exactly the hits the MIDI export writes (" + String (st.hits) + " vs " + String ((int) hits.size()) + ")");
    // stopped transport: silence (after the tails)
    head.playing = false;
    p->setPlayHead (&head);
    AudioBuffer<float> buf (2, 512);
    MidiBuffer m;
    for (int k = 0; k < 400; ++k) { buf.clear(); p->processBlock (buf, m); }
    CHECK (buf.getMagnitude (0, 512) < 1e-4f, "stopping the transport goes quiet");
    p->setPlayHead (nullptr);

    // free run
    p->setParam ("sync", 1); p->setParam ("play", 1);
    int f0 = 0; for (auto& f : p->roleFlash) f0 += f.load();
    for (int k = 0; k < 200; ++k) { buf.clear(); p->processBlock (buf, m); }
    int f1 = 0; for (auto& f : p->roleFlash) f1 += f.load();
    CHECK (f1 - f0 > 10, "Free mode plays on its own clock when Play is on");
    p->setParam ("play", 0);
    for (int k = 0; k < 200; ++k) { buf.clear(); p->processBlock (buf, m); }
    int f2 = 0; for (auto& f : p->roleFlash) f2 += f.load();
    for (int k = 0; k < 100; ++k) { buf.clear(); p->processBlock (buf, m); }
    int f3 = 0; for (auto& f : p->roleFlash) f3 += f.load();
    CHECK (f3 == f2, "Free mode stops when Play is off");

    // MIDI notes play the kit
    p->setParam ("sync", 0);
    MidiBuffer mm; mm.addEvent (MidiMessage::noteOn (1, 36, (uint8) 120), 10);
    buf.clear(); p->processBlock (buf, mm);
    CHECK (buf.getMagnitude (0, 512) > 0.01f, "a MIDI note (GM kick) plays the kick");
}

static void testSamplesAndOutputs()
{
    auto p = make();
    FakeHead head;
    p->applyFactoryPreset (0);
    p->setParam ("variation", 0); p->setParam ("fills", 0); p->setParam ("humanize", 0);
    const auto builtIn = playHost (*p, head, 8.0, 140.0, 0.5, 48000, 512, true);
    const auto msg = p->addFiles (bt::Kick, { writeTestWav ("kickA", 60, 0.5), writeTestWav ("kickB", 70, 0.5) });
    CHECK (p->poolNames (bt::Kick).size() == 2, "two sounds load into the kick (" + msg + ")");
    pump (50);
    const auto smp = playHost (*p, head, 8.0, 140.0, 0.5, 48000, 512, true);
    double d = 0, e = 0;
    for (size_t i = 0; i < std::min (builtIn.mono.size(), smp.mono.size()); ++i) { d += std::pow (builtIn.mono[i] - smp.mono[i], 2.0); e += builtIn.mono[i] * builtIn.mono[i]; }
    CHECK (10 * std::log10 (d / e) > -10.0 && smp.finite, "the kick plays your sound instead of the built-in one");
    p->clearRole (bt::Kick);
    pump (50);
    const auto back = playHost (*p, head, 8.0, 140.0, 0.5, 48000, 512, true);
    CHECK (std::abs (db (back.rms) - db (builtIn.rms)) < 0.5 && back.hits == builtIn.hits, "Clear goes back to the built-in kick");

    // own outputs: the kick on its own bus
    auto q = std::make_unique<BtProcessor>();
    auto layout = q->getBusesLayout();
    for (int i = 1; i < layout.outputBuses.size(); ++i) layout.outputBuses.getReference (i) = AudioChannelSet::stereo();
    CHECK (q->setBusesLayout (layout), "all nine stereo outputs can be enabled");
    q->prepareToPlay (48000, 512);
    q->applyFactoryPreset (0);
    q->setParam ("kick_out", 1);
    q->setPlayHead (&head);
    head.ppq = 0; head.playing = true; head.bpm = 140;
    AudioBuffer<float> buf (18, 512);
    double mainKick = 0, ownKick = 0;
    for (int k = 0; k < 200; ++k)
    {
        MidiBuffer m; buf.clear();
        q->processBlock (buf, m);
        ownKick += buf.getRMSLevel (2, 0, 512) + buf.getRMSLevel (3, 0, 512);
        // the main output still has the snare and hats, but kicks are low: measure its low band roughly by the sum
        mainKick += buf.getRMSLevel (0, 0, 512);
        head.ppq += 140.0 / 60.0 / 48000 * 512;
    }
    q->setPlayHead (nullptr);
    CHECK (ownKick > 0.5 && mainKick > 0.0, "Kick set to Own plays on its own output, the rest stays on the main one");
}

static void testUndo()
{
    auto p = make();
    pump (300); // the first timer tick starts the history
    auto settle = [&] { pump (350); };
    p->noteUserActivity(); p->setParam ("variation", 90.0f); settle();
    p->noteUserActivity();
    auto pat = p->basePattern (bt::Kick); pat.lvl[5] = 3; p->setCustom (bt::Kick, pat); settle();
    p->noteUserActivity(); p->addFiles (bt::Snare, { writeTestWav ("snareA", 200, 0.3) }); settle();
    CHECK (p->undo() && p->poolNames (bt::Snare).isEmpty(), "undo takes back a sound load");
    CHECK (p->undo() && ! p->hasCustom (bt::Kick), "undo takes back a pattern edit");
    CHECK (p->undo() && std::abs (p->getParam ("variation") - 50.0f) < 0.01f, "undo takes back a knob change");
    CHECK (! p->undo(), "undo stops at the start");
    CHECK (p->redo() && std::abs (p->getParam ("variation") - 90.0f) < 0.01f, "redo brings the knob change back");
    CHECK (p->redo() && p->hasCustom (bt::Kick), "redo brings the pattern edit back");
    p->noteUserActivity(); p->setParam ("busy", 80.0f); settle();
    CHECK (! p->canRedo(), "a new edit after undo clears redo");
    for (int i = 0; i < 1100; ++i) { p->setParam ("seed", (float) (1 + i % 9000)); p->checkpoint (true); }
    CHECK (p->historySize() <= BtProcessor::maxHistory, "the history is capped");
}

static void testState()
{
    auto p = make();
    FakeHead head;
    p->applyFactoryPreset (5);
    p->setParam ("seed", 321); p->setParam ("sigNumA", 7); p->setParam ("sigDenA", 8);
    p->setGroups (false, "2+2+3");
    auto pat = p->basePattern (bt::Snare); pat.lvl[3] = 1; pat.roll[3] = bt::RTrip; p->setCustom (bt::Snare, pat);
    p->addFiles (bt::Hat, { writeTestWav ("hatA", 5000, 0.1) });
    p->setParam ("perc_poly", 2); p->setParam ("perc_steps", 7);
    pump (50);
    MemoryBlock mb; p->getStateInformation (mb);
    auto a = make(), b = make();
    a->setStateInformation (mb.getData(), (int) mb.getSize());
    b->setStateInformation (mb.getData(), (int) mb.getSize());
    pump (50);
    CHECK (a->getGroups (false) == "2+2+3" && a->hasCustom (bt::Snare) && a->basePattern (bt::Snare).roll[3] == bt::RTrip, "groupings and edited patterns survive a save and reload");
    CHECK (a->poolNames (bt::Hat).size() == 1 && a->getInt ("perc_poly") == 2, "loaded sounds and role settings survive a save and reload");
    const auto sa = playHost (*a, head, 14.0, 160.0, 0.2, 48000, 512, true);
    const auto sb = playHost (*b, head, 14.0, 160.0, 0.2, 48000, 512, true);
    double d = 0;
    for (size_t i = 0; i < std::min (sa.mono.size(), sb.mono.size()); ++i) d += std::abs (sa.mono[i] - sb.mono[i]);
    CHECK (d < 1e-3 && sa.hits > 20, "two reloads of the same project play identically");

    // user preset round trip
    CHECK (p->saveUserPreset ("Test Preset B34T"), "a user preset saves");
    auto c = make();
    CHECK (c->loadUserPreset (BtSettings::presetsFolder().getChildFile ("Test Preset B34T.b34t")) && c->hasCustom (bt::Snare) && c->poolNames (bt::Hat).size() == 1,
           "a user preset loads with its patterns and sounds");
    BtSettings::presetsFolder().getChildFile ("Test Preset B34T.b34t").deleteFile();
}

static void testMidiExport (const File& outDir)
{
    auto p = make();
    p->applyFactoryPreset (0);
    p->setParam ("abOn", 1); p->setParam ("sigNumB", 7); p->setParam ("sigDenB", 8);
    const auto f = p->writeMidi (8, outDir.getChildFile ("b34t_test.mid"));
    MidiFile mf;
    FileInputStream in (f);
    CHECK (f.existsAsFile() && mf.readFrom (in), "the MIDI export writes a readable file");
    int notes = 0, sigs = 0;
    for (int t = 0; t < mf.getNumTracks(); ++t)
        for (auto* e : *mf.getTrack (t)) { notes += e->message.isNoteOn() ? 1 : 0; sigs += e->message.isTimeSignatureMetaEvent() ? 1 : 0; }
    const auto ps = p->snapshotParams();
    const auto hits = bt::renderHits (p->genSettingsFor (ps), p->timeSpecFor (ps), 8);
    CHECK (notes == (int) hits.size() && notes > 30, "the MIDI file has every hit (" + String (notes) + ")");
    CHECK (sigs >= 4, "the MIDI file marks the time signature changes (" + String (sigs) + ")");
}

static void testRandomize()
{
    auto p = make();
    FakeHead head;
    p->setParam ("snare_level", -6.0f);
    p->addFiles (bt::Kick, { writeTestWav ("kickR", 55, 0.4) });
    int bad = 0;
    for (int i = 0; i < 25; ++i)
    {
        p->randomizeAll();
        pump (5);
        const auto st = playHost (*p, head, 8.0, p->getParam ("bpm"), 1.0);
        if (! st.finite || st.peak > 1.0) { ++bad; std::cout << "  " << p->getPresetName() << ": peak " << db (st.peak) << std::endl; }
    }
    CHECK (bad == 0, "Randomize All, 25 times: always finite and under 0 dBFS");
    CHECK (std::abs (p->getParam ("snare_level") + 6.0f) < 0.01f && p->poolNames (bt::Kick).size() == 1, "Randomize All keeps your sounds and kit levels");
}

static void testSampleRatesAndBlocks()
{
    int bad = 0;
    for (double sr : { 44100.0, 48000.0, 96000.0, 192000.0, 22050.0 })
        for (int block : { 1, 17, 64, 512, 2048, 4096 })
        {
            auto p = make (sr, block);
            FakeHead head;
            p->applyFactoryPreset (block % 20);
            const auto st = playHost (*p, head, 4.0, 150.0, 0.0, sr, block);
            if (! st.finite || st.peak > 1.2 || st.hits < 4) { ++bad; std::cout << "  " << sr << " / " << block << ": hits " << st.hits << " peak " << st.peak << std::endl; }
        }
    CHECK (bad == 0, "every sample rate and block size (1 to 4096) plays and stays finite");
}

static void testInstantDestroy()
{
    auto src = make();
    src->addFiles (bt::Kick, { writeTestWav ("kickI", 60, 0.3) });
    MemoryBlock mb; src->getStateInformation (mb);
    const double rates[] = { 44100, 48000, 88200, 96000, 22050 };
    for (int i = 0; i < 20; ++i)
    {
        auto p = std::make_unique<BtProcessor>();
        p->setPlayConfigDetails (0, 2, rates[i % 5], 256 << (i % 3));
        p->prepareToPlay (rates[i % 5], 256 << (i % 3));
        p->setStateInformation (mb.getData(), (int) mb.getSize());
        if (i % 2 == 0) { std::unique_ptr<AudioProcessorEditor> ed (p->createEditor()); }
    }
    pump (300);
    CHECK (true, "20 instances created, loaded and destroyed at once without a crash");
}

struct AudioThread : Thread
{
    BtProcessor& p;
    FakeHead head;
    explicit AudioThread (BtProcessor& pp) : Thread ("audio"), p (pp) {}
    void run() override
    {
        AudioBuffer<float> buf (2, 256);
        Random r (77);
        p.setPlayHead (&head);
        head.playing = true;
        while (! threadShouldExit())
        {
            MidiBuffer m;
            if (r.nextInt (20) == 0) m.addEvent (MidiMessage::noteOn (1, 35 + r.nextInt (40), (uint8) 90), 0);
            if (r.nextInt (300) == 0) m.addEvent (MidiMessage::allNotesOff (1), 0);
            buf.clear();
            p.processBlock (buf, m);
            for (int ch = 0; ch < 2; ++ch) for (int i = 0; i < 256; ++i) if (! std::isfinite (buf.getSample (ch, i))) bad = true;
            head.ppq += 140.0 / 60.0 / 48000.0 * 256;
            if (r.nextInt (500) == 0) head.ppq = r.nextFloat() * 64.0;
            Thread::sleep (2);
        }
        p.setPlayHead (nullptr);
    }
    std::atomic<bool> bad { false };
};

static void testEditor (const File& outDir)
{
    auto p = make();
    p->editorScale = 1.0f;
    p->scaleFromProject = true;
    std::unique_ptr<BtEditor> ed (dynamic_cast<BtEditor*> (p->createEditor()));
    CHECK (ed != nullptr && ed->getWidth() == BtEditor::W && ed->getHeight() == BtEditor::H, "editor opens at its saved size");
    int zero = 0;
    std::function<void (Component&)> walk = [&] (Component& c)
    {
        for (auto* ch : c.getChildren())
        {
            if (ch->isVisible() && (ch->getWidth() <= 0 || ch->getHeight() <= 0)) { ++zero; std::cout << "  0x0: " << typeid (*ch).name() << std::endl; }
            walk (*ch);
        }
    };
    walk (ed->getContent());
    CHECK (zero == 0, "no visible control is 0x0 (" + String (zero) + ")");
    pump (100);
    saveShot (*ed, outDir.getChildFile ("b34t_editor.png"));
    // with the transport running, the playing view
    AudioThread at (*p);
    at.startThread();
    pump (600);
    ed->selectRole (bt::Hat);
    p->setParam ("hat_poly", 1);
    pump (300);
    saveShot (*ed, outDir.getChildFile ("b34t_editor_playing.png"));
    at.stopThread (2000);
    ed->setSize (BtEditor::W * 7 / 10, BtEditor::H * 7 / 10);
    pump (100);
    saveShot (*ed, outDir.getChildFile ("b34t_editor_70pct.png"));
    CHECK (std::abs (p->editorScale.load() - 0.7f) < 0.01f, "resizing stores the new scale");
    MemoryBlock mb; p->getStateInformation (mb);
    ed.reset();
    auto q = make();
    q->setStateInformation (mb.getData(), (int) mb.getSize());
    std::unique_ptr<AudioProcessorEditor> ed2 (q->createEditor());
    CHECK (std::abs (ed2->getWidth() - BtEditor::W * 0.7) < 2, "editor reopens at the saved smaller size");
}

static void testFuzzWithEditor()
{
    auto p = make();
    std::unique_ptr<AudioProcessorEditor> ed (p->createEditor());
    AudioThread at (*p);
    at.startThread();
    std::atomic<bool> stop { false };
    std::thread automation ([&]
    {
        Random r (9);
        auto& params = p->getParameters();
        while (! stop) { params[r.nextInt (params.size())]->setValueNotifyingHost (r.nextFloat()); std::this_thread::sleep_for (std::chrono::microseconds (300)); }
    });
    std::thread stateThread ([&]
    {
        while (! stop) { MemoryBlock mb; p->getStateInformation (mb); p->setStateInformation (mb.getData(), (int) mb.getSize()); std::this_thread::sleep_for (std::chrono::milliseconds (9)); }
    });
    for (int k = 0; k < 40; ++k)
    {
        pump (40);
        if (k % 6 == 0) p->applyFactoryPreset (k % (int) BtProcessor::factoryPresets().size());
        if (k % 5 == 0) p->addFiles (k % bt::kRoles, { writeTestWav ("fuzz" + String (k % 3), 100.0 + 50 * k, 0.2) });
        if (k % 11 == 0) p->clearRole ((k / 11) % bt::kRoles);
        if (k % 7 == 0) p->randomizeAll();
        if (k % 4 == 0) { auto pat = p->basePattern (k % bt::kRoles); pat.lvl[(size_t) (k % 16)] = 3; p->setCustom (k % bt::kRoles, pat); }
        if (k % 9 == 0) p->setGroups (k % 2 == 0, k % 3 == 0 ? "3+2+2" : "");
        if (k % 8 == 0) p->writeMidi (4);
    }
    stop = true; automation.join(); stateThread.join();
    at.stopThread (2000);
    CHECK (! at.bad.load(), "random automation, state saves, sound loads, edits and MIDI exports from other threads with the editor open: no NaN/inf, no crash");
}

#if JUCE_LINUX
static Display* keepDisplay = nullptr;
#endif

static void testClickStorm (const File& outDir)
{
    auto p = make();
    p->editorScale = 1.0f;
    p->scaleFromProject = true;
    std::unique_ptr<BtEditor> ed (dynamic_cast<BtEditor*> (p->createEditor()));
    ed->setOpaque (true);
    ed->addToDesktop (0);
    ed->setVisible (true);
    pump (300);
    auto* peer = ed->getPeer();
    if (peer == nullptr) { CHECK (false, "editor gets a window for the click storm"); return; }
    AudioThread at (*p);
    at.startThread();
    auto click = [&] (Point<float> pos, bool right = false, int dragDx = 0, bool shift = false)
    {
        int mods = right ? ModifierKeys::rightButtonModifier : ModifierKeys::leftButtonModifier;
        if (shift) mods |= ModifierKeys::shiftModifier;
        const auto t = juce::Time::currentTimeMillis();
        peer->handleMouseEvent (MouseInputSource::InputSourceType::mouse, pos, ModifierKeys(), MouseInputSource::defaultPressure, 0.0f, t);
        peer->handleMouseEvent (MouseInputSource::InputSourceType::mouse, pos, ModifierKeys (mods), MouseInputSource::defaultPressure, 0.0f, t + 1);
        if (dragDx != 0) for (int k = 1; k <= 6; ++k)
            peer->handleMouseEvent (MouseInputSource::InputSourceType::mouse, pos + Point<float> ((float) (dragDx * k / 6), (float) (-dragDx * k / 6)), ModifierKeys (mods), MouseInputSource::defaultPressure, 0.0f, t + 1 + k);
        peer->handleMouseEvent (MouseInputSource::InputSourceType::mouse, pos + Point<float> ((float) dragDx, (float) -dragDx), ModifierKeys(), MouseInputSource::defaultPressure, 0.0f, t + 20);
        MessageManager::getInstance()->runDispatchLoopUntil (15);
    };
    auto centreOf = [&] (Component& c) { return ed->getLocalPoint (&c, c.getLocalBounds().getCentre()).toFloat(); };
    auto closePopups = [&]
    {
        PopupMenu::dismissAllActiveMenus();
        for (int k = Desktop::getInstance().getNumComponents() - 1; k >= 0; --k)
            if (auto* aw = dynamic_cast<AlertWindow*> (Desktop::getInstance().getComponent (k))) aw->exitModalState (0);
        MessageManager::getInstance()->runDispatchLoopUntil (30);
    };

    // 1) prove clicks land
    Segmented* syncSeg = nullptr;
    Knob* varKnob = nullptr;
    TextButton* presetButton = nullptr;
    Button* undoButton = nullptr;
    GridView* gridView = nullptr;
    Array<Rectangle<float>> avoid; // things that open OS dialogs or start an OS drag
    std::function<void (Component&)> find = [&] (Component& c)
    {
        for (auto* ch : c.getChildren())
        {
            if (auto* s = dynamic_cast<Segmented*> (ch)) if (s->buttons.size() == 2 && s->buttons[1]->getButtonText() == "Free") syncSeg = s;
            if (auto* k = dynamic_cast<Knob*> (ch)) if (k->paramId == "variation") varKnob = k;
            if (auto* g = dynamic_cast<GridView*> (ch)) gridView = g;
            if (auto* b = dynamic_cast<TextButton*> (ch))
            {
                if (b->getTooltip() == bthelp::helpFor ("ui.preset")) presetButton = b;
                if (b->getButtonText() == "Load" || b->getButtonText() == "B34T")
                    avoid.add (ed->getLocalArea (b, b->getLocalBounds()).toFloat().expanded (4));
            }
            if (auto* m = dynamic_cast<MidiDragButton*> (ch)) avoid.add (ed->getLocalArea (m, m->getLocalBounds()).toFloat().expanded (4));
            if (auto* b = dynamic_cast<UndoArrowButton*> (ch)) if (b->getTooltip() == bthelp::helpFor ("ui.undo")) undoButton = b;
            find (*ch);
        }
    };
    find (ed->getContent());
    if (syncSeg != nullptr) click (centreOf (*syncSeg->buttons[1]));
    CHECK (p->getInt ("sync") == 1, "click storm: clicking 'Free' sets the sync");
    const float before = p->getParam ("variation");
    if (varKnob != nullptr) click (centreOf (varKnob->slider), false, 40);
    CHECK (std::abs (p->getParam ("variation") - before) > 2.0f, "click storm: dragging a knob changes its parameter");
    pump (450);
    if (undoButton != nullptr) click (centreOf (*undoButton));
    pump (50);
    CHECK (std::abs (p->getParam ("variation") - before) < 0.5f, "click storm: the undo arrow takes the knob drag back");
    if (gridView != nullptr)
    {
        const auto gb = ed->getLocalArea (gridView, gridView->getLocalBounds()).toFloat();
        click ({ gb.getX() + gb.getWidth() * (5.5f / 32.0f), gb.getY() + gb.getHeight() / 16.0f });
    }
    CHECK (p->hasCustom (bt::Kick) && p->basePattern (bt::Kick).lvl[5] == 3, "click storm: clicking the grid adds a kick on step 6");
    const int desk0 = Desktop::getInstance().getNumComponents();
    if (presetButton != nullptr) click (centreOf (*presetButton));
    pump (100);
    CHECK (Desktop::getInstance().getNumComponents() > desk0, "click storm: the preset button opens a menu");
    closePopups();

    // 2) storm: random clicks, drags and right-clicks, audio running the whole time
    Random r (1234);
    int clicks = 0, popupClicks = 0;
    for (int k = 0; k < 500; ++k)
    {
        const Point<float> pos ((float) r.nextInt (ed->getWidth()), (float) r.nextInt (ed->getHeight()));
        bool skip = false;
        for (auto& a : avoid) skip |= a.contains (pos);
        if (skip) continue;
        const int kind = r.nextInt (10);
        click (pos, kind == 0, kind == 1 ? r.nextInt (60) - 30 : 0, kind == 2);
        ++clicks;
        for (int d = 0; d < Desktop::getInstance().getNumComponents(); ++d)
        {
            auto* c = Desktop::getInstance().getComponent (d);
            if (c == ed.get() || dynamic_cast<TooltipWindow*> (c) != nullptr || c->getPeer() == nullptr) continue;
            if (dynamic_cast<AlertWindow*> (c) != nullptr) continue;
            const auto b = c->getLocalBounds();
            if (b.isEmpty()) continue;
            const Point<float> pp ((float) (b.getX() + 10 + r.nextInt (std::max (1, b.getWidth() - 20))), (float) (b.getY() + 10 + r.nextInt (std::max (1, b.getHeight() - 20))));
            const auto t = juce::Time::currentTimeMillis();
            c->getPeer()->handleMouseEvent (MouseInputSource::InputSourceType::mouse, pp, ModifierKeys::leftButtonModifier, 1.0f, 0.0f, t);
            c->getPeer()->handleMouseEvent (MouseInputSource::InputSourceType::mouse, pp, ModifierKeys(), 1.0f, 0.0f, t + 5);
            ++popupClicks;
            break;
        }
        MessageManager::getInstance()->runDispatchLoopUntil (5);
        if (k % 10 == 9) closePopups();
    }
    closePopups();
    ed->setSize (BtEditor::W * 9 / 10, BtEditor::H * 9 / 10);
    for (int k = 0; k < 60; ++k)
    {
        const Point<float> pos ((float) r.nextInt (ed->getWidth()), (float) (80 + r.nextInt (ed->getHeight() - 80)));
        bool skip = false;
        for (auto& a : avoid) skip |= a.transformedBy (AffineTransform::scale (0.9f)).expanded (6).contains (pos);
        if (! skip) click (pos);
    }
    closePopups();
    saveShot (*ed, outDir.getChildFile ("b34t_after_storm.png"), 0.5f);
    at.stopThread (2000);
    std::cout << "  " << clicks << " clicks, " << popupClicks << " inside popups" << std::endl;
    CHECK (popupClicks > 0, "click storm reached inside popup menus");
    CHECK (! at.bad.load(), "click storm with audio running: no NaN/inf, no crash");
    ed->removeFromDesktop();
}

int main (int argc, char** argv)
{
#if JUCE_LINUX
    keepDisplay = XOpenDisplay (nullptr);
    if (keepDisplay != nullptr)
        for (auto* a : { "WM_PROTOCOLS", "WM_DELETE_WINDOW", "WM_TAKE_FOCUS", "_NET_WM_STATE", "_NET_WM_STATE_HIDDEN", "_NET_WM_STATE_FULLSCREEN",
                         "_MOTIF_WM_HINTS", "_NET_WM_WINDOW_TYPE", "_NET_WM_WINDOW_TYPE_NORMAL", "_NET_WM_WINDOW_TYPE_DIALOG", "_NET_WM_PING",
                         "_NET_WM_ICON", "_NET_WM_PID", "_NET_FRAME_EXTENTS", "XdndAware", "_NET_ACTIVE_WINDOW", "_NET_WM_NAME", "UTF8_STRING", "_NET_WM_STATE_SKIP_TASKBAR" })
            XInternAtom (keepDisplay, a, False);
#endif
    ScopedJuceInitialiser_GUI gui;
    const File outDir (argc > 1 ? File::getCurrentWorkingDirectory().getChildFile (argv[1]) : File::getCurrentWorkingDirectory().getChildFile ("testout"));
    outDir.createDirectory();
    const bool quick = SystemStats::getEnvironmentVariable ("BT_QUICK", {}).isNotEmpty();
    std::cout << "==== B34T ====" << std::endl;
    if (auto dbg = SystemStats::getEnvironmentVariable ("BT_DEBUG_PRESET", {}); dbg.isNotEmpty())
    {
        const int idx = dbg.getIntValue();
        if (SystemStats::getEnvironmentVariable ("BT_DEBUG_PAIR", {}).isNotEmpty())
            for (int solo = -1; solo < bt::kRoles; ++solo)
            {
                auto p = make();
                FakeHead head;
                if (solo >= 0) p->setParam (b34t::roleId (solo, "solo"), 1);
                p->applyFactoryPreset (idx - 1);
                auto a = playHost (*p, head, 16.0, p->getParam ("bpm"), 0.0, 48000, 512, true);
                p->applyFactoryPreset (idx);
                auto b = playHost (*p, head, 16.0, p->getParam ("bpm"), 0.0, 48000, 512, true);
                size_t at = 0;
                for (size_t k = 0; k < b.mono.size(); ++k) if (std::abs (b.mono[k]) > std::abs (b.mono[at])) at = k;
                std::cout << "pair solo " << solo << " peaks " << db (a.peak) << " then " << db (b.peak) << " at " << at << std::endl;
                if (solo == -1) for (size_t k = 240; k < 270; ++k) std::cout << b.mono[k] << " ";
                std::cout << std::endl;
            }
        for (int solo = -1; solo < bt::kRoles; ++solo)
        {
            auto p = make();
            FakeHead head;
            p->applyFactoryPreset (idx);
            if (solo >= 0) p->setParam (b34t::roleId (solo, "solo"), 1);
            const auto st = playHost (*p, head, 16.0, p->getParam ("bpm"), 0.0, 48000, 512, true);
            std::cout << "solo " << solo << " peak " << db (st.peak) << " hits " << st.hits << std::endl;
        }
        return 0;
    }

    testHelpCoverage();
    testGenerator();
    testTransport();
    testSamplesAndOutputs();
    testUndo();
    testState();
    testMidiExport (outDir);
    testEditor (outDir);
    if (! quick)
    {
        testPlaysEveryPreset();
        testRandomize();
        testSampleRatesAndBlocks();
        testInstantDestroy();
        testFuzzWithEditor();
        testClickStorm (outDir);
    }
    std::cout << (failures == 0 ? "ALL PASSED" : String (failures) + " FAILED") << std::endl;
    return failures == 0 ? 0 : 1;
}
