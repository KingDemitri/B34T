#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <climits>
#include <cstring>

// ================================================================ settings shared by all instances
namespace
{
juce::CriticalSection settingsLock;
juce::PropertiesFile& settingsFile()
{
    static juce::PropertiesFile f (BtSettings::folder().getChildFile ("settings.xml"),
                                   [] { juce::PropertiesFile::Options o; o.storageFormat = juce::PropertiesFile::storeAsXML; o.millisecondsBeforeSaving = 0; return o; }());
    return f;
}
const char* presetExt() { return ".b34t"; }

// General MIDI drum notes for each role and tone (what the MIDI export writes)
int gmNote (int role, int tone)
{
    switch (role)
    {
        case bt::Kick: return 36;
        case bt::Snare: return 38;
        case bt::Hat: return 42;
        case bt::OpenHat: return 46;
        case bt::Perc: return tone == 1 ? 56 : tone == 2 ? 70 : tone == 3 ? 75 : 37;
        case bt::Toms: return tone == 1 ? 50 : tone == 3 ? 43 : 47;
        case bt::Cymbal: return tone == 1 ? 49 : tone == 3 ? 52 : 51;
        default: return 39;
    }
}

// incoming notes: GM drum notes, or C5..G5 in FL (MIDI 60-67) for the eight roles
bool noteToRole (int note, int& role, int& tone)
{
    tone = 0;
    if (note >= 60 && note < 60 + bt::kRoles) { role = note - 60; return true; }
    switch (note)
    {
        case 35: case 36: role = bt::Kick; return true;
        case 38: case 40: role = bt::Snare; return true;
        case 42: case 44: role = bt::Hat; return true;
        case 46: role = bt::OpenHat; return true;
        case 37: role = bt::Perc; return true;
        case 56: role = bt::Perc; tone = 1; return true;
        case 70: role = bt::Perc; tone = 2; return true;
        case 75: role = bt::Perc; tone = 3; return true;
        case 48: case 50: role = bt::Toms; tone = 1; return true;
        case 45: case 47: role = bt::Toms; tone = 2; return true;
        case 41: case 43: role = bt::Toms; tone = 3; return true;
        case 51: case 59: role = bt::Cymbal; return true;
        case 49: case 57: role = bt::Cymbal; tone = 1; return true;
        case 52: role = bt::Cymbal; tone = 3; return true;
        case 39: role = bt::Extra; return true;
        default: return false;
    }
}

juce::String patternToString (const bt::RolePattern& p)
{
    juce::String s;
    s << (int) p.res << "|" << (int) p.beats << "|";
    for (int i = 0; i < p.cells(); ++i)
        s << juce::String::charToString ((juce::juce_wchar) ('0' + p.lvl[(size_t) i]))
          << juce::String::charToString ((juce::juce_wchar) ('0' + p.roll[(size_t) i]))
          << juce::String::charToString ((juce::juce_wchar) ('0' + p.tone[(size_t) i]));
    return s;
}

bool patternFromString (const juce::String& s, bt::RolePattern& p)
{
    juce::StringArray f;
    f.addTokens (s, "|", {});
    if (f.size() < 3) return false;
    p = {};
    p.res = (uint8_t) juce::jlimit (1, 8, f[0].getIntValue());
    p.beats = (uint8_t) (f[1].getIntValue() == 4 ? 4 : 8);
    const auto cells = f[2];
    for (int i = 0; i < p.cells() && i * 3 + 2 < cells.length(); ++i)
    {
        p.lvl[(size_t) i] = (uint8_t) juce::jlimit (0, 4, (int) (cells[i * 3] - '0'));
        p.roll[(size_t) i] = (uint8_t) juce::jlimit (0, (int) bt::kNumRolls - 1, (int) (cells[i * 3 + 1] - '0'));
        p.tone[(size_t) i] = (uint8_t) juce::jlimit (0, 3, (int) (cells[i * 3 + 2] - '0'));
    }
    return true;
}

} // namespace

namespace BtSettings
{
juce::File folder() { return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("B34T"); }
juce::File presetsFolder() { auto f = folder().getChildFile ("Presets"); f.createDirectory(); return f; }
juce::File midiFolder() { auto f = folder().getChildFile ("MIDI"); f.createDirectory(); return f; }
bool helpTips() { const juce::ScopedLock l (settingsLock); return settingsFile().getBoolValue ("helpTips", true); }
void setHelpTips (bool b) { const juce::ScopedLock l (settingsLock); settingsFile().setValue ("helpTips", b); }
bool hasDefaultScale() { const juce::ScopedLock l (settingsLock); return settingsFile().containsKey ("defaultScale"); }
float defaultScale() { const juce::ScopedLock l (settingsLock); return (float) juce::jlimit (0.6, 1.5, settingsFile().getDoubleValue ("defaultScale", 1.0)); }
void setDefaultScale (float s) { const juce::ScopedLock l (settingsLock); settingsFile().setValue ("defaultScale", s); }
} // namespace BtSettings

// ================================================================ parameters
static juce::AudioProcessorValueTreeState::ParameterLayout makeLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (auto& d : b34t::paramTable())
    {
        const juce::ParameterID pid { d.id, 1 };
        if (d.kind == ParamDef::Choice)
            layout.add (std::make_unique<juce::AudioParameterChoice> (pid, d.name, d.choices, (int) d.def));
        else if (d.kind == ParamDef::Int)
            layout.add (std::make_unique<juce::AudioParameterInt> (pid, d.name, (int) d.lo, (int) d.hi, (int) d.def));
        else
        {
            juce::NormalisableRange<float> r (d.lo, d.hi);
            if (d.centre > 0) r.setSkewForCentre (d.centre);
            layout.add (std::make_unique<juce::AudioParameterFloat> (pid, d.name, r, d.def, juce::AudioParameterFloatAttributes().withLabel (d.unit)));
        }
    }
    return layout;
}

juce::AudioProcessor::BusesProperties BtProcessor::makeBuses()
{
    auto b = BusesProperties().withOutput ("Main", juce::AudioChannelSet::stereo(), true);
    for (int r = 0; r < bt::kRoles; ++r) b = b.withOutput (bt::roleName (r), juce::AudioChannelSet::stereo(), false);
    return b;
}

BtProcessor::BtProcessor()
    : AudioProcessor (makeBuses()), apvts (*this, nullptr, "PARAMS", makeLayout())
{
    for (auto& d : b34t::paramTable())
    {
        defs.push_back (&d);
        raw.push_back (apvts.getRawParameterValue (d.id));
    }
    formats.registerBasicFormats();
    editorScale = BtSettings::defaultScale(); // a saved project overrides this
    roleBuf.setSize (bt::kRoles * 2, kChunk);
    rolePtrs.resize (bt::kRoles * 2);
    setPools (std::make_shared<bt::PoolSet>());
    selectStyle (0, 0);
    pushExtra();
    startTimer (100); // undo history, groupings
}

BtProcessor::~BtProcessor()
{
    *alive = false;
    stopTimer();
}

bool BtProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto main = l.getMainOutputChannelSet();
    if (main != juce::AudioChannelSet::stereo() && main != juce::AudioChannelSet::mono()) return false;
    for (int i = 1; i < l.outputBuses.size(); ++i)
    {
        const auto s = l.outputBuses[i];
        if (! s.isDisabled() && s != juce::AudioChannelSet::stereo() && s != juce::AudioChannelSet::mono()) return false;
    }
    for (auto& in : l.inputBuses) if (! in.isDisabled()) return false;
    return true;
}

void BtProcessor::prepareToPlay (double sampleRate, int)
{
    sr = sampleRate > 1000.0 ? sampleRate : 48000.0;
    engine.prepare (sr);
    sequencer.reset();
    freeQ = 0.0;
    wasFreePlaying = false;
    roleBuf.setSize (bt::kRoles * 2, kChunk, false, true, false);
    {
        const juce::SpinLock::ScopedLockType l (poolLock);
        if (pendingPools != nullptr) engine.setPools (pendingPools);
        poolsDirty = false;
    }
    {
        const juce::SpinLock::ScopedLockType l (extraLock);
        audioExtra = pendingExtra;
        extraDirty = false;
    }
}

PlugParams BtProcessor::snapshotParams() const
{
    PlugParams p;
    for (size_t i = 0; i < defs.size(); ++i) defs[i]->apply (p, raw[i]->load());
    return p;
}

bt::GenSettings BtProcessor::genSettingsFor (const PlugParams& p) const
{
    bt::GenSettings g = p.gen;
    const juce::ScopedLock l (stateLock);
    g.custom = extra.custom;
    g.hasCustom = extra.hasCustom;
    return g;
}

bt::TimeSpec BtProcessor::timeSpecFor (const PlugParams& p) const
{
    bt::TimeSpec ts;
    ts.a.num = p.numA; ts.a.den = p.denA;
    ts.b.num = p.numB; ts.b.den = p.denB;
    {
        const juce::ScopedLock l (stateLock);
        if (extra.metA.num == p.numA) { ts.a.grp = extra.metA.grp; ts.a.nGrp = extra.metA.nGrp; }
        if (extra.metB.num == p.numB) { ts.b.grp = extra.metB.grp; ts.b.nGrp = extra.metB.nGrp; }
    }
    ts.ab = p.ab; ts.barsA = p.barsA; ts.barsB = p.barsB;
    ts.speedB = p.sync == 1 ? (double) p.bpmB / std::max (1.0f, p.bpm) : (double) p.speedB;
    return ts;
}

void BtProcessor::playUiHit (int role)
{
    int s1, z1, s2, z2;
    uiHitFifo.prepareToWrite (1, s1, z1, s2, z2);
    if (z1 > 0) uiHits[(size_t) s1] = role;
    else if (z2 > 0) uiHits[(size_t) s2] = role;
    uiHitFifo.finishedWrite (z1 + z2);
}

// ================================================================ audio
void BtProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals nd;
    const int n = buffer.getNumSamples();
    buffer.clear();
    if (n <= 0) { midi.clear(); return; }
    for (size_t i = 0; i < defs.size(); ++i) defs[i]->apply (params, raw[i]->load());

    if (poolsDirty.load())
    {
        const juce::SpinLock::ScopedTryLockType l (poolLock);
        if (l.isLocked()) { engine.setPools (pendingPools); poolsDirty = false; }
    }
    if (extraDirty.load())
    {
        const juce::SpinLock::ScopedTryLockType l (extraLock);
        if (l.isLocked()) { audioExtra = pendingExtra; extraDirty = false; }
    }

    // the clock
    double bpm = 120.0, ppq = 0.0;
    bool playing = false;
    if (params.sync == 0)
    {
        if (auto* ph = getPlayHead())
            if (auto pos = ph->getPosition())
            {
                if (auto b = pos->getBpm()) bpm = juce::jlimit (20.0, 400.0, *b);
                if (auto q = pos->getPpqPosition()) { ppq = *q; playing = pos->getIsPlaying(); }
            }
        hostBpm = (float) bpm;
        wasFreePlaying = false;
    }
    else
    {
        bpm = juce::jlimit (20.0, 400.0, (double) params.bpm);
        playing = params.play;
        if (playing && ! wasFreePlaying) { freeQ = 0.0; sequencer.reset(); }
        wasFreePlaying = playing;
        ppq = freeQ;
    }
    const double qps = bpm / 60.0 / sr;

    bt::GenSettings gen = params.gen;
    gen.custom = audioExtra.custom;
    gen.hasCustom = audioExtra.hasCustom;
    bt::TimeSpec ts;
    ts.a.num = params.numA; ts.a.den = params.denA;
    ts.b.num = params.numB; ts.b.den = params.denB;
    if (audioExtra.metA.num == params.numA) { ts.a.grp = audioExtra.metA.grp; ts.a.nGrp = audioExtra.metA.nGrp; }
    if (audioExtra.metB.num == params.numB) { ts.b.grp = audioExtra.metB.grp; ts.b.nGrp = audioExtra.metB.nGrp; }
    ts.ab = params.ab; ts.barsA = params.barsA; ts.barsB = params.barsB;
    ts.speedB = params.sync == 1 ? (double) params.bpmB / std::max (1.0f, params.bpm) : (double) params.speedB;

    // which outputs exist (a role set to Own falls back to the main output when its bus is off)
    const int numBuses = getBusCount (false);
    std::array<int, bt::kRoles> busOf {};
    for (int r = 0; r < bt::kRoles; ++r)
        busOf[(size_t) r] = (params.out[(size_t) r] == 1 && r + 1 < numBuses && getChannelCountOfBus (false, r + 1) > 0) ? r + 1 : 0;
    const float og = juce::Decibels::decibelsToGain (params.mix.outDb + bt::sisterAt (params.gen.style, params.gen.sister).trimDb);

    // hits from the editor's audition clicks
    {
        int s1, z1, s2, z2;
        uiHitFifo.prepareToRead (uiHitFifo.getNumReady(), s1, z1, s2, z2);
        for (int i = 0; i < z1 + z2; ++i)
        {
            const int role = uiHits[(size_t) (i < z1 ? s1 + i : s2 + i - z1)];
            engine.trigger (role, 0.9f, 0, 0, params.mix);
            ++roleFlash[role];
        }
        uiHitFifo.finishedRead (z1 + z2);
    }

    auto midiIt = midi.cbegin();
    for (int pos = 0; pos < n; pos += kChunk)
    {
        const int m = std::min (kChunk, n - pos);
        for (int c = 0; c < bt::kRoles * 2; ++c)
        {
            roleBuf.clear (c, 0, m);
            rolePtrs[(size_t) c] = roleBuf.getWritePointer (c);
        }
        const int ne = sequencer.process (gen, ts, ppq + pos * qps, qps, m, playing, events.data());
        int at = 0, e = 0;
        auto renderTo = [&] (int end)
        {
            end = juce::jlimit (at, m, end);
            if (end > at) engine.render (rolePtrs.data(), at, end - at);
            at = end;
        };
        while (true)
        {
            const int nextSeq = e < ne ? events[(size_t) e].offset : INT_MAX;
            const int nextMidi = (midiIt != midi.cend() && (*midiIt).samplePosition < pos + m) ? std::max (0, (*midiIt).samplePosition - pos) : INT_MAX;
            if (nextSeq == INT_MAX && nextMidi == INT_MAX) break;
            if (nextMidi <= nextSeq)
            {
                renderTo (nextMidi);
                const auto msg = (*midiIt).getMessage();
                int role = 0, tone = 0;
                if (msg.isNoteOn() && noteToRole (msg.getNoteNumber(), role, tone))
                {
                    engine.trigger (role, msg.getFloatVelocity(), 0, tone, params.mix);
                    ++roleFlash[role];
                }
                else if (msg.isAllNotesOff() || msg.isAllSoundOff()) engine.allOff();
                ++midiIt;
            }
            else
            {
                renderTo (nextSeq);
                const auto& ev = events[(size_t) e++];
                engine.trigger (ev.role, ev.vel, ev.pick, ev.tone, params.mix);
                ++roleFlash[ev.role];
            }
        }
        renderTo (m);

        // mix the roles to the main output or their own
        for (int r = 0; r < bt::kRoles; ++r)
        {
            const float* l = roleBuf.getReadPointer (r * 2);
            const float* rr = roleBuf.getReadPointer (r * 2 + 1);
            const int bus = busOf[(size_t) r];
            const int ch = getChannelCountOfBus (false, bus);
            const int c0 = getChannelIndexInProcessBlockBuffer (false, bus, 0);
            if (ch >= 2 && c0 + 1 < buffer.getNumChannels())
            {
                buffer.addFrom (c0, pos, l, m, og);
                buffer.addFrom (c0 + 1, pos, rr, m, og);
            }
            else if (ch == 1 && c0 < buffer.getNumChannels())
            {
                buffer.addFrom (c0, pos, l, m, 0.5f * og);
                buffer.addFrom (c0, pos, rr, m, 0.5f * og);
            }
        }
    }
    midi.clear();
    if (params.sync == 1 && playing) freeQ += n * qps;

    // a non-finite block must never reach the host
    for (int c = 0; c < buffer.getNumChannels(); ++c)
    {
        const float* d = buffer.getReadPointer (c);
        for (int i = 0; i < n; ++i)
            if (! std::isfinite (d[i])) { buffer.clear(); engine.allOff(); break; }
    }

    playingBar = playing ? sequencer.currentBar : -1;
    barPhase = playing ? sequencer.phase : -1.0f;
    playingB = sequencer.curIsB;
    if (sequencer.generation != uiGen)
    {
        const juce::SpinLock::ScopedTryLockType l (uiLock);
        if (l.isLocked())
        {
            uiGen = sequencer.generation;
            const auto& bh = sequencer.currentHits();
            uiBar.index = bh.index;
            uiBar.length = bh.length;
            uiBar.fill = bh.fill;
            uiBar.isB = sequencer.curIsB;
            uiBar.num = sequencer.curIsB ? ts.b.num : ts.a.num;
            uiBar.den = sequencer.curIsB ? ts.b.den : ts.a.den;
            for (int r = 0; r < bt::kRoles; ++r)
            {
                const auto& rh = bh.role[(size_t) r];
                const int k = std::min (rh.n, UiBar::kMax);
                uiBar.n[(size_t) r] = k;
                for (int i = 0; i < k; ++i)
                {
                    uiBar.pos[(size_t) r][(size_t) i] = (float) (rh.h[(size_t) i].t / std::max (1e-9, bh.length));
                    uiBar.vel[(size_t) r][(size_t) i] = rh.h[(size_t) i].vel;
                }
            }
        }
    }
    tailSec = engine.tailSeconds (params.mix);
}

bool BtProcessor::readUiBar (UiBar& out) const
{
    const juce::SpinLock::ScopedLockType l (uiLock);
    if (uiBar.index < 0) return false;
    out = uiBar;
    return true;
}

// ================================================================ parameters by id
void BtProcessor::setParam (const juce::String& id, float plainValue)
{
    if (auto* p = apvts.getParameter (id))
        p->setValueNotifyingHost (p->convertTo0to1 (plainValue));
}

float BtProcessor::getParam (const juce::String& id) const
{
    if (auto* v = apvts.getRawParameterValue (id)) return v->load();
    return 0.0f;
}

void BtProcessor::selectStyle (int style, int sister)
{
    style = juce::jlimit (0, bt::numStyles() - 1, style);
    const auto& st = bt::styleAt (style);
    sister = juce::jlimit (0, (int) st.sisters.size() - 1, sister);
    const auto& sis = st.sisters[(size_t) sister];
    setParam ("style", (float) style);
    setParam ("sister", (float) sister);
    setParam ("swing", sis.swing * 100.0f);
    setParam ("bpm", sis.bpm);
    setParam ("bpmB", sis.bpm);
}

juce::StringArray BtProcessor::sisterNames() const
{
    juce::StringArray s;
    for (auto& x : bt::styleAt (getInt ("style")).sisters) s.add (x.name);
    return s;
}

// ================================================================ patterns
bt::RolePattern BtProcessor::basePattern (int role) const
{
    role = juce::jlimit (0, bt::kRoles - 1, role);
    {
        const juce::ScopedLock l (stateLock);
        if (extra.hasCustom[(size_t) role]) return extra.custom[(size_t) role].asTwoBars();
    }
    const auto& rr = bt::sisterAt (getInt ("style"), getInt ("sister")).r[(size_t) role];
    if (rr.pats.empty()) { bt::RolePattern p; p.res = 4; p.beats = 8; return p; }
    return rr.pats[0].asTwoBars();
}

bool BtProcessor::hasCustom (int role) const
{
    const juce::ScopedLock l (stateLock);
    return extra.hasCustom[(size_t) juce::jlimit (0, bt::kRoles - 1, role)];
}

void BtProcessor::setCustom (int role, const bt::RolePattern& p)
{
    {
        const juce::ScopedLock l (stateLock);
        extra.custom[(size_t) juce::jlimit (0, bt::kRoles - 1, role)] = p;
        extra.hasCustom[(size_t) juce::jlimit (0, bt::kRoles - 1, role)] = true;
    }
    pushExtra();
}

void BtProcessor::clearCustom (int role)
{
    {
        const juce::ScopedLock l (stateLock);
        extra.hasCustom[(size_t) juce::jlimit (0, bt::kRoles - 1, role)] = false;
    }
    pushExtra();
}

void BtProcessor::clearAllCustom()
{
    {
        const juce::ScopedLock l (stateLock);
        for (auto& h : extra.hasCustom) h = false;
    }
    pushExtra();
}

juce::String BtProcessor::getGroups (bool b) const
{
    const juce::ScopedLock l (stateLock);
    return b ? extra.groupsB : extra.groupsA;
}

static void parseInto (const juce::String& s, int num, bt::Meter& m)
{
    m = {};
    m.num = num;
    if (s.trim().isNotEmpty()) bt::parseGroups (s.trim().toStdString(), m);
}

bool BtProcessor::setGroups (bool b, const juce::String& text)
{
    {
        const juce::ScopedLock l (stateLock);
        (b ? extra.groupsB : extra.groupsA) = text.trim();
    }
    pushExtra();
    return groupsValid (b);
}

bool BtProcessor::groupsValid (bool b) const
{
    const juce::ScopedLock l (stateLock);
    const auto& s = b ? extra.groupsB : extra.groupsA;
    if (s.isEmpty()) return true;
    const auto& m = b ? extra.metB : extra.metA;
    return m.nGrp > 0;
}

void BtProcessor::pushExtra()
{
    Extra copy;
    {
        const juce::ScopedLock l (stateLock);
        parseInto (extra.groupsA, getInt ("sigNumA"), extra.metA);
        parseInto (extra.groupsB, getInt ("sigNumB"), extra.metB);
        copy = extra;
    }
    {
        const juce::SpinLock::ScopedLockType l (extraLock);
        // strings stay on the message thread: the audio thread only needs the parsed groups
        pendingExtra.custom = copy.custom;
        pendingExtra.hasCustom = copy.hasCustom;
        pendingExtra.metA = copy.metA;
        pendingExtra.metB = copy.metB;
        extraDirty = true;
    }
    ++stateVersion;
}

// ================================================================ sounds
bool BtProcessor::isAudioFile (const juce::File& f) { return f.hasFileExtension ("wav;aif;aiff;flac;mp3;ogg"); }

void BtProcessor::setPools (std::shared_ptr<bt::PoolSet> p)
{
    {
        const juce::ScopedLock l (stateLock);
        p->generation = nextGeneration++;
        pools = p;
        keep.push_back (p);
    }
    {
        const juce::SpinLock::ScopedLockType l (poolLock);
        pendingPools = p.get();
        poolsDirty = true;
    }
    ++stateVersion;
    collectGarbage();
}

bt::PoolPtr BtProcessor::currentPools() const
{
    const juce::ScopedLock l (stateLock);
    return pools;
}

juce::StringArray BtProcessor::poolNames (int role) const
{
    juce::StringArray s;
    if (auto p = currentPools())
        for (auto& smp : p->role[(size_t) juce::jlimit (0, bt::kRoles - 1, role)]) s.add (juce::String (smp->name));
    return s;
}

void BtProcessor::collectGarbage()
{
    const juce::ScopedLock l (stateLock);
    const uint64_t oldest = engine.oldestGenerationInUse();
    const juce::SpinLock::ScopedLockType pl (poolLock);
    keep.erase (std::remove_if (keep.begin(), keep.end(), [&] (const bt::PoolPtr& s)
                                { return s != pools && s.get() != pendingPools && s->generation < oldest && s.use_count() <= 1; }),
                keep.end());
}

std::shared_ptr<bt::Sample> BtProcessor::readFile (const juce::File& f, juce::String& error) const
{
    std::unique_ptr<juce::AudioFormatReader> r (const_cast<juce::AudioFormatManager&> (formats).createReaderFor (f));
    if (r == nullptr) { error = "Can't read " + f.getFileName(); return nullptr; }
    const double sec = (double) r->lengthInSamples / r->sampleRate;
    if (sec > bt::kMaxSampleSec) { error = f.getFileName() + " is longer than 20 seconds"; return nullptr; }
    if (r->lengthInSamples < 16) { error = f.getFileName() + " is too short"; return nullptr; }
    juce::AudioBuffer<float> b ((int) std::min (2u, std::max (1u, r->numChannels)), (int) r->lengthInSamples);
    r->read (&b, 0, (int) r->lengthInSamples, 0, true, b.getNumChannels() > 1);
    auto s = std::make_shared<bt::Sample>();
    s->sampleRate = r->sampleRate;
    s->l.assign (b.getReadPointer (0), b.getReadPointer (0) + b.getNumSamples());
    if (b.getNumChannels() > 1) s->r.assign (b.getReadPointer (1), b.getReadPointer (1) + b.getNumSamples());
    s->name = f.getFileNameWithoutExtension().toStdString();
    s->path = f.getFullPathName().toStdString();
    if (! bt::prepareSample (*s)) { error = f.getFileName() + " is silent"; return nullptr; }
    return s;
}

juce::String BtProcessor::addFiles (int role, const juce::Array<juce::File>& items)
{
    role = juce::jlimit (0, bt::kRoles - 1, role);
    juce::Array<juce::File> files;
    for (auto& f : items)
    {
        if (f.isDirectory())
        {
            auto found = f.findChildFiles (juce::File::findFiles, true, "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg");
            found.sort();
            files.addArray (found);
        }
        else if (isAudioFile (f)) files.add (f);
    }
    auto next = std::make_shared<bt::PoolSet> (*currentPools());
    auto& v = next->role[(size_t) role];
    juce::String firstError;
    int added = 0, failed = 0;
    for (auto& f : files)
    {
        if ((int) v.size() >= bt::kMaxPool) break;
        juce::String err;
        if (auto s = readFile (f, err)) { v.push_back (s); ++added; }
        else { ++failed; if (firstError.isEmpty()) firstError = err; }
    }
    if (added > 0) setPools (next);
    juce::String msg = added == 0 ? juce::String ("No sounds added")
                                  : "Added " + juce::String (added) + (added == 1 ? " sound to " : " sounds to ") + bt::roleName (role);
    if (failed > 0) msg << " (" << failed << " skipped: " << firstError << ")";
    if ((int) v.size() >= bt::kMaxPool) msg << " (full: " << bt::kMaxPool << " max)";
    return msg;
}

void BtProcessor::clearRole (int role)
{
    auto next = std::make_shared<bt::PoolSet> (*currentPools());
    next->role[(size_t) juce::jlimit (0, bt::kRoles - 1, role)].clear();
    setPools (next);
}

void BtProcessor::postMessage (const juce::String& s)
{
    const juce::ScopedLock l (messageLock);
    pendingMessage = s;
}

juce::String BtProcessor::takeMessage()
{
    const juce::ScopedLock l (messageLock);
    auto s = pendingMessage;
    pendingMessage.clear();
    return s;
}

// ================================================================ presets
const std::vector<BtProcessor::FactoryPreset>& BtProcessor::factoryPresets()
{
    // values are plain parameter values, applied on top of the groove defaults. Presets never touch your kit.
    static const std::vector<FactoryPreset> all = [] {
        std::vector<FactoryPreset> v;
        for (int s = 0; s < bt::numStyles(); ++s)
        {
            const auto& st = bt::styleAt (s);
            for (int k = 0; k < (int) st.sisters.size(); ++k)
            {
                const auto& sis = st.sisters[(size_t) k];
                v.push_back ({ st.name, sis.name,
                               { { "style", (float) s }, { "sister", (float) k }, { "bpm", sis.bpm }, { "bpmB", sis.bpm }, { "swing", sis.swing * 100.0f } },
                               {}, {} });
            }
        }
        auto styleIdx = [] (const char* name)
        {
            for (int s = 0; s < bt::numStyles(); ++s) if (bt::styleAt (s).name == name) return (float) s;
            return 0.0f;
        };
        const float trap = styleIdx ("Trap"), drill = styleIdx ("UK Drill"), grime = styleIdx ("Grime"), ukg = styleIdx ("UK Garage"),
                    jungle = styleIdx ("Jungle"), gqom = styleIdx ("Gqom"), half = styleIdx ("Halftime"), metal = styleIdx ("Metal");
        // odd meters
        v.push_back ({ "Odd Meters", "Jungle in 7-8", { { "style", jungle }, { "bpm", 170 }, { "swing", 12 }, { "sigNumA", 7 }, { "sigDenA", 8 } }, {}, {} });
        v.push_back ({ "Odd Meters", "Garage in 5-4", { { "style", ukg }, { "bpm", 132 }, { "swing", 55 }, { "sigNumA", 5 } }, {}, {} });
        v.push_back ({ "Odd Meters", "Halftime in 13-16", { { "style", half }, { "bpm", 172 }, { "sigNumA", 13 }, { "sigDenA", 16 } }, {}, {} });
        v.push_back ({ "Odd Meters", "Grime 9-8 as 2+2+2+3", { { "style", grime }, { "bpm", 140 }, { "sigNumA", 9 }, { "sigDenA", 8 } }, "2+2+2+3", {} });
        v.push_back ({ "Odd Meters", "Gqom in 13-5", { { "style", gqom }, { "bpm", 124 }, { "sigNumA", 13 }, { "sigDenA", 5 } }, {}, {} });
        v.push_back ({ "Odd Meters", "Trap 4-4 into 7-8", { { "style", trap }, { "bpm", 140 }, { "bpmB", 140 }, { "abOn", 1 }, { "sigNumB", 7 }, { "sigDenB", 8 },
                                                            { "barsA", 2 }, { "barsB", 1 } }, {}, {} });
        v.push_back ({ "Odd Meters", "Metal 4-4 to faster 3-4", { { "style", metal }, { "sister", 1 }, { "bpm", 160 }, { "bpmB", 200 }, { "speedB", 1.25f },
                                                                  { "abOn", 1 }, { "sigNumB", 3 }, { "sigDenB", 4 }, { "barsA", 2 }, { "barsB", 2 } }, {}, {} });
        v.push_back ({ "Odd Meters", "Drill 6-8 into 4-4", { { "style", drill }, { "bpm", 142 }, { "bpmB", 142 }, { "sigNumA", 6 }, { "sigDenA", 8 }, { "abOn", 1 },
                                                             { "sigNumB", 4 }, { "sigDenB", 4 }, { "barsA", 3 }, { "barsB", 1 } }, "3+3", {} });
        // polyrhythm
        v.push_back ({ "Polyrhythm", "Drill hats in 5", { { "style", drill }, { "bpm", 142 }, { "hat_poly", 1 }, { "hat_steps", 5 }, { "hat_hits", 5 } }, {}, {} });
        v.push_back ({ "Polyrhythm", "Garage perc 3 over 2 beats", { { "style", ukg }, { "bpm", 132 }, { "swing", 55 }, { "perc_poly", 1 }, { "perc_steps", 3 },
                                                                      { "perc_hits", 3 }, { "perc_span", 2 } }, {}, {} });
        v.push_back ({ "Polyrhythm", "Halftime perc 7-step drift", { { "style", half }, { "bpm", 172 }, { "perc_poly", 2 }, { "perc_steps", 7 },
                                                                      { "perc_hits", 3 }, { "perc_rate", 3 } }, {}, {} });
        v.push_back ({ "Polyrhythm", "Ragga cowbell 7 against 4", { { "style", jungle }, { "sister", 1 }, { "bpm", 165 }, { "swing", 10 }, { "perc_poly", 2 },
                                                                     { "perc_steps", 7 }, { "perc_hits", 4 }, { "perc_rate", 3 } }, {}, {} });
        v.push_back ({ "Polyrhythm", "Gqom toms 5 over 3 beats", { { "style", gqom }, { "bpm", 124 }, { "toms_poly", 1 }, { "toms_steps", 5 }, { "toms_hits", 4 },
                                                                    { "toms_span", 3 } }, {}, {} });
        return v;
    }();
    return all;
}

void BtProcessor::resetGroove()
{
    for (auto& d : b34t::paramTable())
        if (d.groove) setParam (d.id, d.def);
}

void BtProcessor::resetToDefaults()
{
    for (auto& d : b34t::paramTable()) setParam (d.id, d.def);
    {
        const juce::ScopedLock l (stateLock);
        for (auto& h : extra.hasCustom) h = false;
        extra.groupsA.clear(); extra.groupsB.clear();
    }
    selectStyle (0, 0);
    pushExtra();
}

void BtProcessor::applyFactoryPreset (int i)
{
    const auto& all = factoryPresets();
    if (i < 0 || i >= (int) all.size()) return;
    const auto& fp = all[(size_t) i];
    resetGroove();
    {
        const juce::ScopedLock l (stateLock);
        for (auto& h : extra.hasCustom) h = false;
        extra.groupsA = fp.groupsA;
        extra.groupsB = fp.groupsB;
    }
    for (auto& kv : fp.values) setParam (kv.first, kv.second);
    pushExtra();
    setPresetInfo (fp.name, i);
}

bool BtProcessor::saveUserPreset (const juce::String& name)
{
    const auto clean = juce::File::createLegalFileName (name.trim()).replace ("&", "and").replace ("/", "-");
    if (clean.isEmpty()) return false;
    juce::ValueTree t;
    {
        const juce::ScopedLock l (stateLock);
        t = stateTree (true);
    }
    t.removeProperty ("uiScale", nullptr);
    t.removeProperty ("factoryIndex", nullptr);
    t.setProperty ("preset", clean, nullptr);
    auto f = BtSettings::presetsFolder().getChildFile (clean + presetExt());
    juce::MemoryBlock mb;
    {
        juce::MemoryOutputStream rawOut (mb, false);
        juce::GZIPCompressorOutputStream gz (rawOut, 6);
        t.writeToStream (gz);
    }
    if (f.replaceWithData (mb.getData(), mb.getSize())) { setPresetInfo (clean, -1); return true; }
    return false;
}

bool BtProcessor::loadUserPreset (const juce::File& f)
{
    juce::MemoryBlock mb;
    if (! f.loadFileAsData (mb)) return false;
    juce::MemoryInputStream in (mb, false);
    juce::GZIPDecompressorInputStream gz (in);
    auto t = juce::ValueTree::readFromStream (gz);
    if (! t.hasType ("B34T")) return false;
    applyStateTree (t, true);
    setPresetInfo (f.getFileNameWithoutExtension(), -1);
    return true;
}

// ================================================================ one-click changes
void BtProcessor::mutate()
{
    juce::Random r;
    const int cur = getInt ("seed");
    int s = cur;
    while (s == cur) s = 1 + r.nextInt (9999);
    setParam ("seed", (float) s);
}

void BtProcessor::randomizeAll()
{
    juce::Random r;
    const int style = r.nextInt (bt::numStyles());
    const int sister = r.nextInt ((int) bt::styleAt (style).sisters.size());
    resetGroove();
    clearAllCustom();
    {
        const juce::ScopedLock l (stateLock);
        extra.groupsA.clear(); extra.groupsB.clear();
    }
    selectStyle (style, sister);
    const auto& sis = bt::sisterAt (style, sister);
    setParam ("seed", (float) (1 + r.nextInt (9999)));
    setParam ("variation", 25.0f + 50.0f * r.nextFloat());
    setParam ("busy", 30.0f + 40.0f * r.nextFloat());
    setParam ("fills", 20.0f + 60.0f * r.nextFloat());
    setParam ("humanize", 5.0f + 35.0f * r.nextFloat());
    setParam ("swing", juce::jlimit (0.0f, 100.0f, sis.swing * 100.0f + (r.nextFloat() - 0.5f) * 20.0f));
    setParam ("phrase", (float) (1 + r.nextInt (2)));
    static const int meters[][2] = { { 7, 8 }, { 5, 4 }, { 3, 4 }, { 6, 8 }, { 9, 8 }, { 5, 8 }, { 11, 8 }, { 13, 16 }, { 7, 4 }, { 15, 16 } };
    if (r.nextFloat() < 0.3f)
    {
        const auto& m = meters[r.nextInt (10)];
        setParam ("sigNumA", (float) m[0]); setParam ("sigDenA", (float) m[1]);
    }
    if (r.nextFloat() < 0.25f)
    {
        const auto& m = meters[r.nextInt (10)];
        static const float speeds[] = { 1.0f, 1.0f, 0.75f, 1.25f, 1.5f };
        const float sp = speeds[r.nextInt (5)];
        setParam ("abOn", 1.0f);
        setParam ("sigNumB", (float) m[0]); setParam ("sigDenB", (float) m[1]);
        setParam ("barsA", (float) (1 + r.nextInt (4)));
        setParam ("barsB", (float) (1 + r.nextInt (2)));
        setParam ("speedB", sp);
        setParam ("bpmB", juce::jlimit (20.0f, 400.0f, sis.bpm * sp));
    }
    if (r.nextFloat() < 0.3f)
    {
        static const int roles[] = { bt::Hat, bt::Perc, bt::OpenHat, bt::Toms };
        const int role = roles[r.nextInt (4)];
        const int steps = 3 + r.nextInt (7);
        setParam (b34t::roleId (role, "poly"), (float) (1 + r.nextInt (2)));
        setParam (b34t::roleId (role, "steps"), (float) steps);
        setParam (b34t::roleId (role, "hits"), (float) (1 + r.nextInt (steps)));
        setParam (b34t::roleId (role, "rot"), (float) r.nextInt (steps));
        setParam (b34t::roleId (role, "rate"), (float) (2 + r.nextInt (3)));
    }
    pushExtra();
    setPresetInfo ("Random: " + juce::String (bt::styleAt (style).name) + " " + juce::String (sis.name), -1);
}

// ================================================================ MIDI export
juce::File BtProcessor::writeMidi (int bars, const juce::File& dest) const
{
    bars = juce::jlimit (1, 256, bars);
    const PlugParams p = snapshotParams();
    const bt::GenSettings g = genSettingsFor (p);
    const bt::TimeSpec ts = timeSpecFor (p);
    const auto hits = bt::renderHits (g, ts, bars);
    const double bpm = p.sync == 1 ? (double) p.bpm : (double) hostBpm.load();
    constexpr int tpq = 960;

    juce::MidiMessageSequence seq;
    seq.addEvent (juce::MidiMessage::tempoMetaEvent ((int) std::lround (60000000.0 / bpm)), 0);
    // time signatures where they can be written (power-of-two notes, B at the same speed)
    auto pow2 = [] (int d) { return d > 0 && (d & (d - 1)) == 0; };
    int lastNum = -1, lastDen = -1;
    for (int b = 0; b < bars; ++b)
    {
        const auto bi = bt::barByIndex (ts, b);
        const auto& m = bi.isB ? ts.b : ts.a;
        if ((m.num != lastNum || m.den != lastDen) && pow2 (m.den) && std::abs (bi.speed - 1.0) < 1e-6)
        {
            seq.addEvent (juce::MidiMessage::timeSignatureMetaEvent (m.num, m.den), bi.hostStart * tpq);
            lastNum = m.num; lastDen = m.den;
        }
    }
    for (auto& h : hits)
    {
        const int note = gmNote (h.role, h.tone);
        const auto vel = (juce::uint8) juce::jlimit (1, 127, (int) std::lround (h.vel * 127.0f));
        const double t = h.q * tpq;
        seq.addEvent (juce::MidiMessage::noteOn (10, note, vel), t);
        seq.addEvent (juce::MidiMessage::noteOff (10, note), t + tpq / 8.0);
    }
    seq.updateMatchedPairs();
    juce::MidiFile mf;
    mf.setTicksPerQuarterNote (tpq);
    mf.addTrack (seq);

    juce::File f = dest;
    if (f == juce::File())
    {
        auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("B34T");
        dir.createDirectory();
        const auto name = juce::File::createLegalFileName ("B34T " + juce::String (bt::styleAt (g.style).name) + " "
                                                           + juce::String (bt::sisterAt (g.style, g.sister).name) + " " + juce::String (bars) + " bars");
        f = dir.getChildFile (name + ".mid");
    }
    f.deleteFile();
    juce::FileOutputStream out (f);
    if (! out.openedOk()) return {};
    mf.writeTo (out);
    out.flush();
    return f;
}

// ================================================================ state
juce::ValueTree BtProcessor::stateTree (bool withPools) const
{
    juce::ValueTree root ("B34T");
    root.setProperty ("version", 1, nullptr);
    juce::ValueTree paramTree ("PARAMS");
    for (auto& d : b34t::paramTable()) paramTree.setProperty (d.id, getParam (d.id), nullptr);
    root.addChild (paramTree, -1, nullptr);
    root.setProperty ("preset", presetName, nullptr);
    root.setProperty ("factoryIndex", factoryIndex.load(), nullptr);
    root.setProperty ("uiScale", editorScale.load(), nullptr);
    root.setProperty ("midiBars", midiBars, nullptr);
    root.setProperty ("groupsA", extra.groupsA, nullptr);
    root.setProperty ("groupsB", extra.groupsB, nullptr);
    juce::ValueTree cust ("CUSTOM");
    for (int r = 0; r < bt::kRoles; ++r)
        if (extra.hasCustom[(size_t) r]) cust.setProperty (bt::roleKey (r), patternToString (extra.custom[(size_t) r]), nullptr);
    root.addChild (cust, -1, nullptr);
    if (withPools && pools != nullptr)
    {
        juce::ValueTree pt ("POOLS");
        for (int r = 0; r < bt::kRoles; ++r)
            for (auto& s : pools->role[(size_t) r])
            {
                juce::ValueTree st ("SOUND");
                st.setProperty ("role", r, nullptr);
                st.setProperty ("path", juce::String (s->path), nullptr);
                st.setProperty ("name", juce::String (s->name), nullptr);
                pt.addChild (st, -1, nullptr);
            }
        root.addChild (pt, -1, nullptr);
    }
    return root;
}

void BtProcessor::applyStateTree (const juce::ValueTree& root, bool withPools)
{
    auto paramTree = root.getChildWithName ("PARAMS");
    for (auto& d : b34t::paramTable())
    {
        const float v = paramTree.isValid() && paramTree.hasProperty (d.id) ? (float) paramTree.getProperty (d.id) : d.def;
        setParam (d.id, v);
    }
    midiBars = juce::jlimit (1, 256, (int) root.getProperty ("midiBars", midiBars));
    {
        const juce::ScopedLock l (stateLock);
        extra.groupsA = root.getProperty ("groupsA", "").toString();
        extra.groupsB = root.getProperty ("groupsB", "").toString();
        auto cust = root.getChildWithName ("CUSTOM");
        for (int r = 0; r < bt::kRoles; ++r)
        {
            bt::RolePattern p;
            extra.hasCustom[(size_t) r] = cust.isValid() && cust.hasProperty (bt::roleKey (r))
                                          && patternFromString (cust.getProperty (bt::roleKey (r)).toString(), p);
            if (extra.hasCustom[(size_t) r]) extra.custom[(size_t) r] = p;
        }
    }
    pushExtra();
    if (withPools)
    {
        auto next = std::make_shared<bt::PoolSet>();
        int missing = 0;
        auto pt = root.getChildWithName ("POOLS");
        for (int i = 0; pt.isValid() && i < pt.getNumChildren(); ++i)
        {
            auto st = pt.getChild (i);
            const int r = juce::jlimit (0, bt::kRoles - 1, (int) st.getProperty ("role", 0));
            const juce::File f (st.getProperty ("path").toString());
            if ((int) next->role[(size_t) r].size() >= bt::kMaxPool) continue;
            juce::String err;
            if (auto s = f.existsAsFile() ? readFile (f, err) : nullptr) next->role[(size_t) r].push_back (s);
            else ++missing;
        }
        setPools (next);
        if (missing > 0) postMessage (juce::String (missing) + (missing == 1 ? " sound wasn't found" : " sounds weren't found") + " (moved or deleted files)");
    }
}

void BtProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    const juce::ScopedLock l (stateLock);
    juce::MemoryOutputStream out (destData, false);
    stateTree (true).writeToStream (out);
}

void BtProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto t = juce::ValueTree::readFromData (data, (size_t) sizeInBytes);
    if (! t.hasType ("B34T")) return;
    const juce::ScopedLock l (stateLock);
    editorScale = juce::jlimit (0.6f, 1.5f, (float) t.getProperty ("uiScale", editorScale.load()));
    scaleFromProject = t.hasProperty ("uiScale");
    presetName = t.getProperty ("preset", "Init").toString();
    factoryIndex = (int) t.getProperty ("factoryIndex", -1);
    applyStateTree (t, true);
    historyResetPending = true; // a project load starts a fresh undo history
    ++stateVersion;
}

// ================================================================ undo / redo
uint64_t BtProcessor::fullHash() const
{
    uint64_t h = 1469598103934665603ull;
    auto mix = [&h] (uint64_t v) { h = (h ^ v) * 1099511628211ull; };
    for (auto* r : raw)
    {
        const float v = r->load();
        uint32_t bits;
        std::memcpy (&bits, &v, sizeof bits);
        mix (bits);
    }
    mix ((uint64_t) (uintptr_t) pools.get());
    mix ((uint64_t) presetName.hashCode64());
    mix ((uint64_t) extra.groupsA.hashCode64());
    mix ((uint64_t) extra.groupsB.hashCode64());
    for (int r = 0; r < bt::kRoles; ++r) mix (extra.hasCustom[(size_t) r] ? extra.custom[(size_t) r].hash() : 7);
    return h;
}

BtProcessor::Snapshot BtProcessor::makeSnapshot() const
{
    Snapshot s;
    {
        juce::MemoryOutputStream rawOut (s.packed, false);
        juce::GZIPCompressorOutputStream gz (rawOut, 6);
        stateTree (false).writeToStream (gz);
    }
    s.pools = pools;
    return s;
}

void BtProcessor::applySnapshot (const Snapshot& s)
{
    juce::MemoryInputStream in (s.packed, false);
    juce::GZIPDecompressorInputStream gz (in);
    auto tree = juce::ValueTree::readFromStream (gz);
    if (! tree.isValid()) return;
    if (s.pools != pools)
    {
        // the snapshot's own set comes back (a copy with a new generation, so the audio thread swaps to it)
        setPools (std::make_shared<bt::PoolSet> (*s.pools));
        history[(size_t) historyPos].pools = pools;
    }
    applyStateTree (tree, false);
    presetName = tree.getProperty ("preset", "Init").toString();
    factoryIndex = (int) tree.getProperty ("factoryIndex", -1);
    ++stateVersion;
    baselineHash = pendingHash = fullHash();
    pendingTicks = 0;
    userTouched = false;
}

void BtProcessor::captureIfChanged (bool userEdit)
{
    const auto h = fullHash();
    if (historyPos >= 0 && h == baselineHash) return;
    if (historyPos < 0 || ! userEdit)
    {
        if (historyPos < 0) { history.clear(); history.push_back (makeSnapshot()); historyPos = 0; }
        else history[(size_t) historyPos] = makeSnapshot();
    }
    else
    {
        history.erase (history.begin() + historyPos + 1, history.end());
        history.push_back (makeSnapshot());
        if ((int) history.size() > maxHistory) history.erase (history.begin());
        historyPos = (int) history.size() - 1;
    }
    baselineHash = pendingHash = fullHash();
    pendingTicks = 0;
}

bool BtProcessor::undo()
{
    const juce::ScopedLock l (stateLock);
    captureIfChanged (true);
    if (! canUndo()) return false;
    --historyPos;
    applySnapshot (history[(size_t) historyPos]);
    return true;
}

bool BtProcessor::redo()
{
    const juce::ScopedLock l (stateLock);
    captureIfChanged (true);
    if (! canRedo()) return false;
    ++historyPos;
    applySnapshot (history[(size_t) historyPos]);
    return true;
}

void BtProcessor::timerCallback()
{
    const juce::ScopedTryLock tl (stateLock);
    if (! tl.isLocked()) return; // the host is saving or loading right now: try again next tick
    collectGarbage();
    // groupings are parsed against the current beat counts
    if (extra.metA.num != getInt ("sigNumA") || extra.metB.num != getInt ("sigNumB")) pushExtra();
    if (historyResetPending.exchange (false)) { history.clear(); historyPos = -1; captureIfChanged (false); return; }
    const auto h = fullHash();
    if (h == baselineHash || juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown()) return;
    if (h != pendingHash) { pendingHash = h; pendingTicks = 0; }
    else if (++pendingTicks >= 2) { captureIfChanged (userTouched.load()); userTouched = false; }
}

// ================================================================ editor + factory
juce::AudioProcessorEditor* BtProcessor::createEditor() { return new BtEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new BtProcessor(); }
