#include "PluginEditor.h"

using namespace juce;

juce::Colour pal::roleColour (int role)
{
    static const Colour c[] = { Colour (0xffff7a3d), Colour (0xffffc84a), Colour (0xff4fd1c5), Colour (0xff7fd8ff),
                                Colour (0xffb491ff), Colour (0xffff9ec4), Colour (0xffc9e265), Colour (0xffffa76b) };
    return c[jlimit (0, bt::kRoles - 1, role)];
}

// ============================================================ look & feel
BtLook::BtLook()
{
    setColour (ResizableWindow::backgroundColourId, pal::bg);
    setColour (Label::textColourId, pal::text);
    setColour (Slider::textBoxTextColourId, pal::text.withAlpha (0.85f));
    setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    setColour (Slider::textBoxBackgroundColourId, Colours::transparentBlack);
    setColour (Slider::textBoxHighlightColourId, pal::accent.withAlpha (0.4f));
    setColour (PopupMenu::backgroundColourId, Colour (0xff1d1a17));
    setColour (PopupMenu::textColourId, pal::text);
    setColour (PopupMenu::highlightedBackgroundColourId, pal::accent.withAlpha (0.9f));
    setColour (PopupMenu::highlightedTextColourId, Colours::black);
    setColour (PopupMenu::headerTextColourId, pal::dim);
    setColour (TextButton::buttonColourId, pal::panelHi);
    setColour (TextButton::buttonOnColourId, pal::accent);
    setColour (TextButton::textColourOffId, pal::text);
    setColour (TextButton::textColourOnId, Colours::black);
    setColour (ToggleButton::textColourId, pal::text);
    setColour (ComboBox::backgroundColourId, pal::panelHi);
    setColour (ComboBox::textColourId, pal::text);
    setColour (ComboBox::outlineColourId, pal::border);
    setColour (ComboBox::arrowColourId, pal::accent);
    setColour (TextEditor::backgroundColourId, pal::panelHi);
    setColour (TextEditor::textColourId, pal::text);
    setColour (TextEditor::outlineColourId, pal::border);
    setColour (TextEditor::focusedOutlineColourId, pal::accent);
    setColour (TextEditor::highlightColourId, pal::accent.withAlpha (0.4f));
    setColour (CaretComponent::caretColourId, pal::accent);
    setColour (AlertWindow::backgroundColourId, pal::panel);
    setColour (AlertWindow::textColourId, pal::text);
    setColour (AlertWindow::outlineColourId, pal::border);
    setColour (TooltipWindow::backgroundColourId, Colour (0xff26221e));
    setColour (TooltipWindow::textColourId, pal::text);
    setColour (TooltipWindow::outlineColourId, pal::accent.withAlpha (0.6f));
}

void BtLook::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, Slider& s)
{
    const auto b = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (3.0f);
    const float r = jmin (b.getWidth(), b.getHeight()) * 0.5f;
    const auto c = b.getCentre();
    const float ang = a0 + pos * (a1 - a0);
    const float stroke = jmax (3.0f, r * 0.17f);
    const int ci = (int) s.getProperties().getWithDefault ("col", 0);
    const auto col = ci == 1 ? pal::gold : (ci == 2 ? pal::teal : pal::accent);
    Path trackArc; trackArc.addCentredArc (c.x, c.y, r - stroke * 0.5f, r - stroke * 0.5f, 0, a0, a1, true);
    g.setColour (pal::track); g.strokePath (trackArc, PathStrokeType (stroke, PathStrokeType::curved, PathStrokeType::rounded));
    Path val; val.addCentredArc (c.x, c.y, r - stroke * 0.5f, r - stroke * 0.5f, 0, a0, ang, true);
    g.setColour (s.isEnabled() ? col : pal::dim); g.strokePath (val, PathStrokeType (stroke, PathStrokeType::curved, PathStrokeType::rounded));
    const float inner = r - stroke * 1.9f;
    g.setGradientFill (ColourGradient (Colour (0xff2e2a26), c.x, c.y - inner, Colour (0xff141210), c.x, c.y + inner, false));
    g.fillEllipse (Rectangle<float> (inner * 2, inner * 2).withCentre (c));
    g.setColour (pal::border); g.drawEllipse (Rectangle<float> (inner * 2, inner * 2).withCentre (c), 1.0f);
    g.setColour (pal::text);
    g.drawLine ({ c.getPointOnCircumference (inner * 0.25f, ang), c.getPointOnCircumference (inner * 0.82f, ang) }, 2.2f);
}

void BtLook::drawToggleButton (Graphics& g, ToggleButton& b, bool highlighted, bool)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    const bool on = b.getToggleState();
    const auto onCol = b.getProperties().contains ("onColour") ? Colour ((uint32) (int64) b.getProperties()["onColour"]) : pal::accent;
    g.setColour (on ? onCol : (highlighted ? pal::panelHi.brighter (0.1f) : pal::panelHi));
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (on ? onCol : pal::border); g.drawRoundedRectangle (r, 6.0f, 1.0f);
    g.setColour (on ? Colours::black : (b.isEnabled() ? pal::text : pal::dim));
    g.setFont (pal::font (13.5f, true));
    g.drawFittedText (b.getButtonText(), r.toNearestInt(), Justification::centred, 1);
}

void BtLook::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool highlighted, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    const bool on = b.getToggleState();
    auto col = on ? pal::accent : pal::panelHi;
    if (! on && highlighted) col = col.brighter (0.12f);
    if (down) col = col.darker (0.1f);
    g.setColour (col); g.fillRoundedRectangle (r, 6.0f);
    g.setColour (on ? pal::accent : pal::border); g.drawRoundedRectangle (r, 6.0f, 1.0f);
}

void BtLook::drawComboBox (Graphics& g, int w, int h, bool, int, int, int, int, ComboBox& box)
{
    auto r = Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
    g.setColour (box.isMouseOver() ? pal::panelHi.brighter (0.08f) : pal::panelHi);
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (pal::border); g.drawRoundedRectangle (r, 6.0f, 1.0f);
    Path p;
    const float cx = (float) w - 13.0f, cy = (float) h * 0.5f;
    p.addTriangle (cx - 4.5f, cy - 2.5f, cx + 4.5f, cy - 2.5f, cx, cy + 3.0f);
    g.setColour (pal::accent); g.fillPath (p);
}

// ============================================================ controls
static String formatValue (double v, const String& unit, const String& id)
{
    const double a = std::abs (v);
    if (id.endsWith ("_span") && v < 0.05) return "Bar";
    if (unit == "x") return String (v, 2) + "x";
    const int dec = (unit == "%" || unit == "BPM" || a >= 100) ? (unit == "BPM" ? 1 : 0) : (a >= 10 ? 1 : 2);
    const String t = String (v, dec);
    return unit.isNotEmpty() ? t + " " + unit : t;
}

Knob::Knob (AudioProcessorValueTreeState& s, const String& id, const String& label, int colour) : paramId (id)
{
    slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (Slider::TextBoxBelow, false, 80, 16);
    slider.setMouseDragSensitivity (220);
    slider.getProperties().set ("col", colour);
    att = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (s, id, slider);
    slider.setTooltip (bthelp::helpFor (id));
    if (auto* p = s.getParameter (id))
    {
        slider.setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
        const auto unit = p->getLabel();
        if (dynamic_cast<AudioParameterInt*> (p) == nullptr)
        {
            slider.textFromValueFunction = [unit, id] (double v) { return formatValue (v, unit, id); };
            slider.valueFromTextFunction = [] (const String& t) { return t.retainCharacters ("-0123456789.").getDoubleValue(); };
        }
        slider.updateText();
    }
    name.setText (label.toUpperCase(), dontSendNotification);
    name.setFont (pal::font (11.5f, true));
    name.setJustificationType (Justification::centred);
    name.setColour (Label::textColourId, pal::dim.brighter (0.3f));
    name.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (slider);
    addAndMakeVisible (name);
}

void Knob::resized()
{
    auto r = getLocalBounds();
    name.setBounds (r.removeFromTop (14));
    slider.setTextBoxStyle (Slider::TextBoxBelow, false, r.getWidth(), 16);
    slider.setBounds (r);
}

NumBox::NumBox (AudioProcessorValueTreeState& s, const String& id, const String& label)
{
    slider.setSliderStyle (Slider::IncDecButtons);
    slider.setIncDecButtonsMode (Slider::incDecButtonsDraggable_Vertical);
    slider.setTextBoxStyle (Slider::TextBoxLeft, false, 60, 26);
    slider.setColour (Slider::textBoxBackgroundColourId, pal::panelHi);
    slider.setColour (Slider::textBoxOutlineColourId, pal::border);
    slider.setColour (Slider::textBoxTextColourId, pal::text);
    att = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (s, id, slider);
    slider.setTooltip (bthelp::helpFor (id));
    if (auto* p = s.getParameter (id))
        if (dynamic_cast<AudioParameterFloat*> (p) != nullptr)
        {
            const auto unit = p->getLabel();
            slider.setNumDecimalPlacesToDisplay (1);
            slider.textFromValueFunction = [unit, id] (double v) { return formatValue (v, unit, id); };
            slider.valueFromTextFunction = [] (const String& t) { return t.retainCharacters ("-0123456789.").getDoubleValue(); };
            slider.updateText();
        }
    name.setText (label.toUpperCase(), dontSendNotification);
    name.setFont (pal::font (11.5f, true));
    name.setColour (Label::textColourId, pal::dim.brighter (0.3f));
    name.setJustificationType (Justification::centredLeft);
    name.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (slider);
    if (label.isNotEmpty()) addAndMakeVisible (name);
}

void NumBox::resized()
{
    auto r = getLocalBounds();
    if (name.isVisible()) name.setBounds (r.removeFromTop (14));
    slider.setTextBoxStyle (Slider::TextBoxLeft, false, jmax (30, r.getWidth() - 30), r.getHeight());
    slider.setBounds (r);
}

ParamToggle::ParamToggle (AudioProcessorValueTreeState& s, const String& id, const String& buttonText)
{
    setButtonText (buttonText);
    setTooltip (bthelp::helpFor (id));
    att = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (s, id, *this);
}

Segmented::Segmented (AudioProcessorValueTreeState& s, const String& id)
{
    auto* p = dynamic_cast<AudioParameterChoice*> (s.getParameter (id));
    jassert (p != nullptr);
    for (int i = 0; p != nullptr && i < p->choices.size(); ++i)
    {
        auto* b = buttons.add (new TextButton (p->choices[i]));
        b->setClickingTogglesState (false);
        b->setTooltip (bthelp::helpFor (id));
        b->onClick = [this, i] { if (att) att->setValueAsCompleteGesture ((float) i); };
        addAndMakeVisible (b);
    }
    if (p != nullptr)
    {
        att = std::make_unique<ParameterAttachment> (*p, [this] (float v) { show ((int) std::lround (v)); });
        att->sendInitialUpdate();
    }
}

void Segmented::show (int index)
{
    for (int i = 0; i < buttons.size(); ++i) buttons[i]->setToggleState (i == index, dontSendNotification);
}

void Segmented::resized()
{
    auto r = getLocalBounds();
    const int n = jmax (1, buttons.size());
    const int w = (r.getWidth() - (n - 1) * 3) / n;
    for (auto* b : buttons) { b->setBounds (r.removeFromLeft (w)); r.removeFromLeft (3); }
}

ParamCombo::ParamCombo (AudioProcessorValueTreeState& s, const String& id)
{
    if (auto* p = dynamic_cast<AudioParameterChoice*> (s.getParameter (id)))
        for (int i = 0; i < p->choices.size(); ++i) addItem (p->choices[i], i + 1);
    setTooltip (bthelp::helpFor (id));
    setJustificationType (Justification::centredLeft);
    att = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (s, id, *this);
}

void UndoArrowButton::paintButton (Graphics& g, bool over, bool down)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (pal::panelHi.brighter (down ? 0.2f : over ? 0.1f : 0.0f));
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (pal::border); g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, 1.0f);
    const auto col = isEnabled() ? (over ? pal::accent : pal::text) : pal::text.withAlpha (0.25f);
    const float cx = r.getCentreX(), cy = r.getCentreY(), u = r.getHeight() * 0.07f;
    Path p;
    p.startNewSubPath (cx - 3.2f * u, cy - 1.6f * u);
    p.lineTo (cx + 1.2f * u, cy - 1.6f * u);
    p.addCentredArc (cx + 1.2f * u, cy + 0.4f * u, 2.0f * u, 2.0f * u, 0.0f, 0.0f, MathConstants<float>::pi, false);
    p.lineTo (cx - 1.0f * u, cy + 2.4f * u);
    Path head;
    head.addTriangle (cx - 4.6f * u, cy - 1.6f * u, cx - 2.6f * u, cy - 3.3f * u, cx - 2.6f * u, cy + 0.1f * u);
    if (isRedo)
    {
        const auto flip = AffineTransform::scale (-1.0f, 1.0f, cx, cy);
        p.applyTransform (flip); head.applyTransform (flip);
    }
    g.setColour (col);
    g.strokePath (p, PathStrokeType (2.0f, PathStrokeType::curved, PathStrokeType::rounded));
    g.fillPath (head);
}

// ============================================================ MIDI drag
MidiDragButton::MidiDragButton (BtProcessor& p) : proc (p)
{
    setTooltip (bthelp::helpFor ("ui.midi"));
    setMouseCursor (MouseCursor::DraggingHandCursor);
}

void MidiDragButton::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (over ? pal::panelHi.brighter (0.12f) : pal::panelHi);
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (pal::gold.withAlpha (dragging ? 1.0f : 0.7f)); g.drawRoundedRectangle (r, 6.0f, 1.2f);
    g.setColour (pal::gold);
    g.setFont (pal::font (14.0f, true));
    g.drawText ("DRAG MIDI", getLocalBounds().withTrimmedBottom (12), Justification::centred);
    g.setColour (pal::dim);
    g.setFont (pal::font (11.0f));
    g.drawText (String (proc.midiBars) + " bars", getLocalBounds().withTrimmedTop (22), Justification::centred);
}

void MidiDragButton::mouseDown (const MouseEvent&) { dragging = false; }

void MidiDragButton::mouseDrag (const MouseEvent& e)
{
    if (dragging || e.getDistanceFromDragStart() < 6) return;
    dragging = true;
    repaint();
    const auto f = proc.writeMidi (proc.midiBars);
    if (f.existsAsFile())
    {
        Component::SafePointer<MidiDragButton> safe (this);
        DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this, [safe] { if (safe != nullptr) { safe->dragging = false; safe->repaint(); } });
    }
    else if (onMessage) onMessage ("Couldn't write the MIDI file");
}

void MidiDragButton::mouseUp (const MouseEvent& e)
{
    if (! dragging && ! e.mouseWasDraggedSinceMouseDown()) showMenu();
    dragging = false;
    repaint();
}

void MidiDragButton::showMenu()
{
    PopupMenu m;
    m.addSectionHeader ("Length (from bar 1)");
    for (int b : { 1, 2, 4, 8, 16, 32, 64 }) m.addItem (b, String (b) + (b == 1 ? " bar" : " bars"), true, proc.midiBars == b);
    m.addSeparator();
    m.addItem (1000, "Save to the B34T MIDI folder");
    m.addItem (1001, "Open the MIDI folder");
    Component::SafePointer<MidiDragButton> safe (this);
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (this), [safe] (int r) { if (safe != nullptr) safe->handleMenu (r); });
}

void MidiDragButton::handleMenu (int r)
{
    if (r <= 0) return;
    if (r < 1000) { proc.midiBars = r; repaint(); return; }
    if (r == 1000)
    {
        const auto tmp = proc.writeMidi (proc.midiBars);
        if (! tmp.existsAsFile()) { if (onMessage) onMessage ("Couldn't write the MIDI file"); return; }
        auto dest = BtSettings::midiFolder().getNonexistentChildFile (tmp.getFileNameWithoutExtension(), ".mid", false);
        tmp.copyFileTo (dest);
        if (onMessage) onMessage ("Saved " + dest.getFileName());
    }
    else if (r == 1001) BtSettings::midiFolder().startAsProcess();
}

// ============================================================ role header
RoleHeader::RoleHeader (BtProcessor& p, int r)
    : proc (p), role (r), mute (p.apvts, b34t::roleId (r, "mute"), "M"), solo (p.apvts, b34t::roleId (r, "solo"), "S")
{
    setTooltip (bthelp::helpFor ("ui.role"));
    solo.getProperties().set ("onColour", (int64) pal::gold.getARGB());
    addAndMakeVisible (mute);
    addAndMakeVisible (solo);
    refresh();
}

void RoleHeader::refresh()
{
    names = proc.poolNames (role);
    custom = proc.hasCustom (role);
    poly = proc.getInt (b34t::roleId (role, "poly"));
    repaint();
}

void RoleHeader::tick()
{
    const int f = proc.roleFlash[role].load();
    if (f != seenFlash) { seenFlash = f; flash = 1.0f; }
    if (flash > 0.0f) { flash = std::max (0.0f, flash - 0.15f); repaint(); }
    const int pm = proc.getInt (b34t::roleId (role, "poly"));
    if (pm != poly) { poly = pm; repaint(); }
}

void RoleHeader::resized()
{
    auto r = getLocalBounds().reduced (6, 0);
    auto right = r.removeFromRight (58).withSizeKeepingCentre (58, 24);
    mute.setBounds (right.removeFromLeft (27));
    right.removeFromLeft (4);
    solo.setBounds (right);
}

void RoleHeader::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f, 2.0f);
    const auto col = pal::roleColour (role);
    g.setColour (selected ? pal::panelHi.brighter (0.06f) : pal::panelHi.withAlpha (0.55f));
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (dragOver ? pal::accent : (selected ? col : pal::border));
    g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, selected || dragOver ? 1.6f : 1.0f);
    // the flash bar
    g.setColour (col.withAlpha (0.35f + 0.65f * flash));
    g.fillRoundedRectangle (r.withWidth (5.0f).reduced (0.0f, 6.0f).translated (4.0f, 0.0f), 2.0f);
    auto t = getLocalBounds().reduced (16, 5).withTrimmedRight (60);
    g.setColour (pal::text);
    g.setFont (pal::font (15.0f, true));
    g.drawText (bt::roleName (role), t.removeFromTop (20), Justification::centredLeft);
    String sub = names.isEmpty() ? String ("Built-in") : (names.size() == 1 ? names[0] : String (names.size()) + " sounds: " + names[0]);
    if (poly == 1) sub = "Polyrhythm  |  " + sub;
    else if (poly == 2) sub = "Polymeter  |  " + sub;
    else if (custom) sub = "Edited  |  " + sub;
    g.setColour (names.isEmpty() ? pal::dim : col.withAlpha (0.9f));
    g.setFont (pal::font (12.0f));
    g.drawText (sub, t, Justification::topLeft, true);
}

void RoleHeader::mouseDown (const MouseEvent&)
{
    if (onSelect) onSelect (role);
}

bool RoleHeader::isInterestedInFileDrag (const StringArray& files)
{
    for (auto& f : files) if (File (f).isDirectory() || BtProcessor::isAudioFile (File (f))) return true;
    return false;
}

void RoleHeader::filesDropped (const StringArray& files, int, int)
{
    dragOver = false;
    Array<File> fs;
    for (auto& f : files) fs.add (File (f));
    proc.noteUserActivity();
    const auto msg = proc.addFiles (role, fs);
    refresh();
    if (onSelect) onSelect (role);
    if (onMessage) onMessage (msg);
}

// ============================================================ grid
GridView::GridView (BtProcessor& p) : proc (p)
{
    setTooltip (bthelp::helpFor ("ui.grid"));
    refreshPatterns();
}

void GridView::refreshPatterns()
{
    for (int r = 0; r < bt::kRoles; ++r)
    {
        pats[(size_t) r] = proc.basePattern (r);
        polyMode[(size_t) r] = proc.getInt (b34t::roleId (r, "poly"));
    }
    repaint();
}

void GridView::tick()
{
    if (playingView)
    {
        UiBar b;
        if (proc.readUiBar (b) && b.index != bar.index) { bar = b; haveBar = true; repaint(); }
    }
    const float ph = proc.barPhase.load();
    const int64_t pb = proc.playingBar.load();
    if (std::abs (ph - shownPhase) > 0.002f || pb != shownBar) { shownPhase = ph; shownBar = pb; repaint(); }
    bool changed = false;
    for (int r = 0; r < bt::kRoles; ++r)
    {
        const int pm = proc.getInt (b34t::roleId (r, "poly"));
        if (pm != polyMode[(size_t) r]) changed = true;
    }
    if (changed) refreshPatterns();
}

int GridView::rowAt (float y) const { return jlimit (0, bt::kRoles - 1, (int) (y / ((float) getHeight() / bt::kRoles))); }

int GridView::cellAt (int role, float x) const
{
    const int n = pats[(size_t) role].cells();
    return jlimit (0, n - 1, (int) (x / (float) getWidth() * (float) n));
}

void GridView::paint (Graphics& g)
{
    const float W = (float) getWidth(), rh = (float) getHeight() / bt::kRoles;
    g.setColour (Colour (0xff141210));
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 6.0f);
    for (int r = 0; r < bt::kRoles; ++r)
    {
        const float y = r * rh;
        const auto col = pal::roleColour (r);
        auto row = Rectangle<float> (0, y, W, rh).reduced (0, 3);
        if (playingView)
        {
            // what's playing this bar
            g.setColour (pal::cell);
            g.fillRoundedRectangle (row, 4.0f);
            if (haveBar)
            {
                // beat lines of this bar's meter
                const int beats = jmax (1, bar.num);
                g.setColour (pal::border.withAlpha (0.6f));
                for (int k = 1; k < beats; ++k) g.fillRect (row.getX() + row.getWidth() * k / beats, row.getY() + 2, 1.0f, row.getHeight() - 4);
                for (int i = 0; i < bar.n[(size_t) r]; ++i)
                {
                    const float x = row.getX() + row.getWidth() * bar.pos[(size_t) r][(size_t) i];
                    const float v = bar.vel[(size_t) r][(size_t) i];
                    const float h = row.getHeight() * (0.3f + 0.7f * v);
                    g.setColour (col.withAlpha (0.45f + 0.55f * v));
                    g.fillRoundedRectangle (x, row.getBottom() - h, jmax (3.0f, W / 96.0f), h, 1.5f);
                }
            }
        }
        else if (polyMode[(size_t) r] != 0)
        {
            // a role on its own cycle: its Euclidean steps
            const int n = jlimit (1, 64, proc.getInt (b34t::roleId (r, "steps")));
            const int k = proc.getInt (b34t::roleId (r, "hits"));
            const int rot = proc.getInt (b34t::roleId (r, "rot"));
            const float cw = row.getWidth() / (float) n;
            for (int i = 0; i < n; ++i)
            {
                auto c = Rectangle<float> (row.getX() + i * cw, row.getY(), cw, row.getHeight()).reduced (jmin (2.0f, cw * 0.1f), 4.0f);
                const bool on = bt::euclidOn (i, k, n, rot);
                g.setColour (on ? col.withAlpha (((i + rot) % n == 0) ? 1.0f : 0.7f) : pal::cell);
                g.fillEllipse (c.withSizeKeepingCentre (jmin (c.getWidth(), c.getHeight()), jmin (c.getWidth(), c.getHeight())));
            }
            g.setColour (pal::text.withAlpha (0.6f));
            g.setFont (pal::font (11.5f, true));
            g.drawText (polyMode[(size_t) r] == 1 ? "OWN CYCLE: POLYRHYTHM" : "OWN CYCLE: POLYMETER", row.reduced (6, 2), Justification::topRight);
        }
        else
        {
            const auto& p = pats[(size_t) r];
            const int n = p.cells();
            const float cw = row.getWidth() / (float) n;
            for (int i = 0; i < n; ++i)
            {
                auto c = Rectangle<float> (row.getX() + i * cw, row.getY(), cw, row.getHeight()).reduced (jmin (1.5f, cw * 0.12f), 0.0f);
                const int beat = i / p.res;
                const int lvl = p.lvl[(size_t) i];
                g.setColour ((beat / 4) % 2 == 0 ? (beat % 2 == 0 ? pal::cell : pal::cell.brighter (0.05f)) : (beat % 2 == 0 ? pal::cell.brighter (0.09f) : pal::cell.brighter (0.13f)));
                g.fillRoundedRectangle (c, 2.5f);
                if (lvl > 0)
                {
                    const float v = bt::levelVel (lvl);
                    const float h = c.getHeight() * (0.35f + 0.65f * v);
                    g.setColour (col.withAlpha (0.5f + 0.5f * v));
                    g.fillRoundedRectangle (c.withTop (c.getBottom() - h).reduced (1.0f, 0.0f), 2.0f);
                    if (lvl == 4) { g.setColour (Colours::white.withAlpha (0.85f)); g.fillRect (c.withHeight (2.5f).reduced (2.0f, 0.0f).translated (0, 2)); }
                    if (p.roll[(size_t) i] != 0 || p.tone[(size_t) i] != 0)
                    {
                        static const char* rollMark[] = { "", "r", "R", "t", "T", "f" };
                        static const char* toneMark[] = { "", "h", "m", "l" };
                        g.setColour (Colours::black.withAlpha (0.8f));
                        g.setFont (pal::font (jmin (12.0f, cw * 0.8f), true));
                        g.drawText (String (rollMark[p.roll[(size_t) i] % 6]) + toneMark[p.tone[(size_t) i] % 4], c.toNearestInt(), Justification::centred);
                    }
                }
            }
            // bar line between the two bars
            g.setColour (pal::dim.withAlpha (0.8f));
            g.fillRect (row.getCentreX() - 1.0f, row.getY(), 2.0f, row.getHeight());
        }
    }
    // the playhead
    if (shownPhase >= 0.0f)
    {
        float x;
        if (playingView) x = shownPhase * W;
        else
        {
            // pattern view: the two-bar phrase position (odd meters only roughly line up)
            const float half = (shownBar >= 0 && (shownBar & 1)) ? 0.5f : 0.0f;
            x = (half + shownPhase * 0.5f) * W;
        }
        g.setColour (pal::text.withAlpha (0.7f));
        g.fillRect (x - 1.0f, 0.0f, 2.0f, (float) getHeight());
    }
}

void GridView::setCell (int role, int cell, int level)
{
    auto p = pats[(size_t) role];
    if (cell < 0 || cell >= p.cells()) return;
    p.lvl[(size_t) cell] = (uint8_t) level;
    if (level == 0) { p.roll[(size_t) cell] = 0; p.tone[(size_t) cell] = 0; }
    pats[(size_t) role] = p;
    proc.setCustom (role, p);
    repaint();
}

void GridView::mouseDown (const MouseEvent& e)
{
    paintRole = -1;
    const int role = rowAt (e.position.y);
    if (onSelect) onSelect (role);
    if (playingView) { if (onMessage) onMessage ("Switch to Pattern to edit"); return; }
    if (polyMode[(size_t) role] != 0) { if (onMessage) onMessage (String (bt::roleName (role)) + " is on its own cycle: set Cycle to Style to edit its steps"); return; }
    const int cell = cellAt (role, e.position.x);
    proc.noteUserActivity();
    if (e.mods.isPopupMenu()) { showCellMenu (role, cell); return; }
    const int cur = pats[(size_t) role].lvl[(size_t) cell];
    const int level = e.mods.isShiftDown() ? (cur == 4 ? 0 : 4) : (cur > 0 ? 0 : 3);
    paintRole = role; paintLevel = level; lastPaintCell = cell;
    setCell (role, cell, level);
}

void GridView::mouseDrag (const MouseEvent& e)
{
    if (paintRole < 0 || playingView) return;
    const int cell = cellAt (paintRole, e.position.x);
    if (cell == lastPaintCell) return;
    lastPaintCell = cell;
    setCell (paintRole, cell, paintLevel);
}

void GridView::showCellMenu (int role, int cell)
{
    const auto& p = pats[(size_t) role];
    const int lvl = p.lvl[(size_t) cell];
    PopupMenu m;
    m.addSectionHeader (String (bt::roleName (role)) + ": step " + String (cell + 1));
    m.addItem (1, "Ghost", true, lvl == 1);
    m.addItem (2, "Soft", true, lvl == 2);
    m.addItem (3, "Normal", true, lvl == 3);
    m.addItem (4, "Accent (never varies)", true, lvl == 4);
    m.addItem (5, "Off", true, lvl == 0);
    PopupMenu rolls;
    for (int i = 0; i < bt::kNumRolls; ++i) rolls.addItem (10 + i, bt::rollName (i), true, lvl > 0 && p.roll[(size_t) cell] == i);
    m.addSubMenu ("Roll / flam", rolls);
    if (role == bt::Toms || role == bt::Perc || role == bt::Cymbal)
    {
        static const char* toms[] = { "Mid", "High", "Mid", "Low" };
        static const char* perc[] = { "Rim", "Cowbell", "Shaker", "Clave" };
        static const char* cym[] = { "Ride", "Crash", "Ride", "China" };
        const char** names = role == bt::Toms ? toms : role == bt::Perc ? perc : cym;
        PopupMenu tones;
        for (int i = 0; i < 4; ++i)
            if (! (i == 2 && role != bt::Perc)) tones.addItem (20 + i, names[i], true, lvl > 0 && p.tone[(size_t) cell] == i);
        m.addSubMenu ("Sound", tones);
    }
    m.addSeparator();
    PopupMenu grids;
    grids.addItem (30, "1/16", true, p.res == 4);
    grids.addItem (31, "1/8 triplets", true, p.res == 3);
    grids.addItem (33, "1/16 triplets", true, p.res == 6);
    grids.addItem (32, "1/32", true, p.res == 8);
    m.addSubMenu ("Grid for this row", grids);
    m.addItem (42, "Copy bar 1 to bar 2");
    m.addItem (40, "Clear this row");
    m.addItem (41, "Back to style", proc.hasCustom (role));
    Component::SafePointer<GridView> safe (this);
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (this).withMousePosition(), [safe, role, cell] (int r) { if (safe != nullptr) safe->handleCellMenu (role, cell, r); });
}

void GridView::handleCellMenu (int role, int cell, int r)
{
    if (r <= 0) return;
    proc.noteUserActivity();
    auto p = pats[(size_t) role];
    if (r >= 1 && r <= 5) { setCell (role, cell, r == 5 ? 0 : r); return; }
    if (r >= 10 && r < 10 + bt::kNumRolls)
    {
        if (p.lvl[(size_t) cell] == 0) p.lvl[(size_t) cell] = 3;
        p.roll[(size_t) cell] = (uint8_t) (r - 10);
    }
    else if (r >= 20 && r < 24)
    {
        if (p.lvl[(size_t) cell] == 0) p.lvl[(size_t) cell] = 3;
        p.tone[(size_t) cell] = (uint8_t) (r - 20);
    }
    else if (r == 30) p = p.resampled (4);
    else if (r == 31) p = p.resampled (3);
    else if (r == 33) p = p.resampled (6);
    else if (r == 32) p = p.resampled (8);
    else if (r == 40) { const auto res = p.res; p = {}; p.res = res; p.beats = 8; }
    else if (r == 42)
    {
        const int half = p.cells() / 2;
        for (int i = 0; i < half; ++i)
        {
            p.lvl[(size_t) (i + half)] = p.lvl[(size_t) i];
            p.roll[(size_t) (i + half)] = p.roll[(size_t) i];
            p.tone[(size_t) (i + half)] = p.tone[(size_t) i];
        }
    }
    else if (r == 41) { proc.clearCustom (role); refreshPatterns(); return; }
    proc.setCustom (role, p);
    refreshPatterns();
}

// ============================================================ role panel
RolePanel::RolePanel (BtProcessor& p) : proc (p)
{
    load.setTooltip (bthelp::helpFor ("ui.load"));
    clear.setTooltip (bthelp::helpFor ("ui.clear"));
    backToStyle.setTooltip (bthelp::helpFor ("ui.backToStyle"));
    audition.setTooltip (bthelp::helpFor ("ui.audition"));
    load.onClick = [this] { openLoadDialog(); };
    clear.onClick = [this] { proc.noteUserActivity(); proc.clearRole (role); if (onMessage) onMessage (String (bt::roleName (role)) + " is back on the built-in sound"); };
    backToStyle.onClick = [this] { proc.noteUserActivity(); proc.clearCustom (role); };
    audition.onClick = [this] { proc.playUiHit (role); };
    for (auto* b : { &load, &clear, &backToStyle, &audition }) addAndMakeVisible (b);
    setRole (0);
}

void RolePanel::setRole (int r)
{
    r = jlimit (0, bt::kRoles - 1, r);
    if (r == role) return;
    role = r;
    auto& s = proc.apvts;
    auto id = [r] (const char* x) { return b34t::roleId (r, x); };
    level = std::make_unique<Knob> (s, id ("level"), "Level");
    pan = std::make_unique<Knob> (s, id ("pan"), "Pan");
    tune = std::make_unique<Knob> (s, id ("tune"), "Tune");
    decay = std::make_unique<Knob> (s, id ("decay"), "Decay");
    vary = std::make_unique<Knob> (s, id ("vary"), "Vary", 1);
    steps = std::make_unique<Knob> (s, id ("steps"), "Steps", 2);
    hits = std::make_unique<Knob> (s, id ("hits"), "Hits", 2);
    rot = std::make_unique<Knob> (s, id ("rot"), "Rotate", 2);
    span = std::make_unique<Knob> (s, id ("span"), "Span", 2);
    out = std::make_unique<Segmented> (s, id ("out"));
    poly = std::make_unique<Segmented> (s, id ("poly"));
    pick = std::make_unique<ParamCombo> (s, id ("pick"));
    rate = std::make_unique<ParamCombo> (s, id ("rate"));
    for (Component* c : std::initializer_list<Component*> { level.get(), pan.get(), tune.get(), decay.get(), vary.get(), steps.get(), hits.get(), rot.get(), span.get(),
                                                            out.get(), poly.get(), pick.get(), rate.get() })
        addAndMakeVisible (c);
    resized();
    tick();
    repaint();
}

void RolePanel::resized()
{
    if (level == nullptr) return;
    auto r = getLocalBounds().reduced (14, 0);
    auto top = r.withTrimmedTop (30).removeFromTop (30);
    top.removeFromLeft (230);
    for (auto* b : { &load, &clear, &backToStyle, &audition })
    {
        const int w = b == &backToStyle ? 120 : 76;
        b->setBounds (top.removeFromLeft (w));
        top.removeFromLeft (6);
    }
    auto row1 = Rectangle<int> (r.getX(), 72, r.getWidth(), 98);
    for (auto* k : { level.get(), pan.get(), tune.get(), decay.get(), vary.get() }) k->setBounds (row1.removeFromLeft (92).reduced (3, 0));
    row1.removeFromLeft (20);
    auto col = row1.removeFromLeft (260);
    out->setBounds (col.removeFromTop (44).withTrimmedTop (14).withHeight (28));
    col.removeFromTop (12);
    pick->setBounds (col.removeFromTop (44).withTrimmedTop (14).withHeight (28));
    auto row2 = Rectangle<int> (r.getX(), 186, r.getWidth(), 86);
    poly->setBounds (row2.removeFromLeft (330).withTrimmedTop (22).withHeight (30));
    row2.removeFromLeft (16);
    for (auto* k : { steps.get(), hits.get(), rot.get(), span.get() }) k->setBounds (row2.removeFromLeft (84).reduced (3, 0));
    row2.removeFromLeft (10);
    rate->setBounds (row2.removeFromLeft (110).withTrimmedTop (22).withHeight (30));
}

void RolePanel::paint (Graphics& g)
{
    auto r = getLocalBounds();
    g.setColour (pal::panel); g.fillRoundedRectangle (r.toFloat(), 10.0f);
    g.setColour (pal::border); g.drawRoundedRectangle (r.toFloat().reduced (0.5f), 10.0f, 1.0f);
    const auto col = pal::roleColour (role);
    g.setColour (col); g.setFont (pal::font (16.0f, true));
    g.drawText (String (bt::roleName (role)).toUpperCase(), 16, 8, 220, 22, Justification::centredLeft);
    g.setColour (pal::dim); g.setFont (pal::font (12.5f));
    g.drawText (soundText, 16, 34, 210, 22, Justification::centredLeft, true);
    g.setColour (pal::dim.brighter (0.3f)); g.setFont (pal::font (11.5f, true));
    if (out != nullptr)
    {
        g.drawText ("OUTPUT", out->getX(), out->getY() - 15, 120, 14, Justification::centredLeft);
        g.drawText ("WHICH SOUND", pick->getX(), pick->getY() - 15, 160, 14, Justification::centredLeft);
        g.drawText ("CYCLE", poly->getX(), poly->getY() - 17, 120, 14, Justification::centredLeft);
        g.drawText ("STEP LENGTH", rate->getX(), rate->getY() - 17, 120, 14, Justification::centredLeft);
    }
}

void RolePanel::tick()
{
    if (level == nullptr) return;
    const auto names = proc.poolNames (role);
    const String t = names.isEmpty() ? String ("Built-in sound (drop yours on the row)") : String (names.size()) + (names.size() == 1 ? " sound: " : " sounds: ") + names[0];
    if (t != soundText) { soundText = t; repaint(); }
    const int pm = proc.getInt (b34t::roleId (role, "poly"));
    const float on = pm != 0 ? 1.0f : 0.35f;
    for (auto* k : { steps.get(), hits.get(), rot.get() }) { k->setAlpha (on); k->setEnabled (pm != 0); }
    span->setAlpha (pm == 1 ? 1.0f : 0.35f); span->setEnabled (pm == 1);
    rate->setAlpha (pm == 2 ? 1.0f : 0.35f); rate->setEnabled (pm == 2);
    backToStyle.setEnabled (proc.hasCustom (role));
    clear.setEnabled (! names.isEmpty());
}

void RolePanel::openLoadDialog()
{
    chooser = std::make_unique<FileChooser> ("Sounds for " + String (bt::roleName (role)), File(), "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg");
    Component::SafePointer<RolePanel> safe (this);
    chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::canSelectDirectories
                              | FileBrowserComponent::canSelectMultipleItems,
                          [safe] (const FileChooser& fc) { if (safe != nullptr) safe->filesChosen (fc.getResults()); });
}

void RolePanel::filesChosen (const Array<File>& files)
{
    if (files.isEmpty()) return;
    proc.noteUserActivity();
    const auto msg = proc.addFiles (role, files);
    if (onMessage) onMessage (msg);
}

// ============================================================ editor
BtEditor::BtEditor (BtProcessor& p)
    : AudioProcessorEditor (p), proc (p),
      play (p.apvts, "play", "Play"), sync (p.apvts, "sync"), bpm (p.apvts, "bpm"), midiBtn (p), out (p.apvts, "outGain", "Output"),
      seed (p.apvts, "seed"),
      variation (p.apvts, "variation", "Variation", 1), busy (p.apvts, "busy", "Busy", 1), fills (p.apvts, "fills", "Fills", 1),
      swing (p.apvts, "swing", "Swing"), humanize (p.apvts, "humanize", "Humanize"), phrase (p.apvts, "phrase"),
      numA (p.apvts, "sigNumA"), denA (p.apvts, "sigDenA"), numB (p.apvts, "sigNumB"), denB (p.apvts, "sigDenB"),
      barsA (p.apvts, "barsA", "Bars of A"), barsB (p.apvts, "barsB", "Bars of B"),
      abOn (p.apvts, "abOn", "A <-> B switch"), bpmB (p.apvts, "bpmB", "Tempo B", 2), speedB (p.apvts, "speedB", "Speed B", 2),
      grid (p), rolePanel (p)
{
    float savedScale = jlimit (0.6f, 1.5f, proc.editorScale.load()); // read before setResizable() can resize us
    if (! proc.scaleFromProject && ! BtSettings::hasDefaultScale())
        if (auto* d = Desktop::getInstance().getDisplays().getPrimaryDisplay())
            savedScale = jlimit (0.6f, savedScale, 0.92f * (float) d->userBounds.getHeight() / (float) H); // first open: fit the screen
    content.setLookAndFeel (&look);
    content.painter = [this] (Graphics& g) { paintContent (g); };
    addAndMakeVisible (content);
    content.setBounds (0, 0, W, H);

    logo.setTooltip (bthelp::helpFor ("ui.logo"));
    logo.onClick = [this] { showLogoMenu(); };
    logo.setColour (TextButton::textColourOffId, pal::accent);
    presetBtn.setTooltip (bthelp::helpFor ("ui.preset"));
    presetBtn.onClick = [this] { showPresetMenu(); };
    prev.setTooltip (bthelp::helpFor ("ui.prev"));
    next.setTooltip (bthelp::helpFor ("ui.next"));
    prev.onClick = [this] { stepPreset (-1); };
    next.onClick = [this] { stepPreset (1); };
    save.setTooltip (bthelp::helpFor ("ui.save"));
    save.onClick = [this] { askPresetName(); };
    undoBtn.setTooltip (bthelp::helpFor ("ui.undo"));
    redoBtn.setTooltip (bthelp::helpFor ("ui.redo"));
    undoBtn.onClick = [this] { doUndo (false); };
    redoBtn.onClick = [this] { doUndo (true); };
    randAll.setTooltip (bthelp::helpFor ("ui.randAll"));
    randAll.onClick = [this] { proc.noteUserActivity(); proc.randomizeAll(); flash ("Randomized (your sounds and kit levels kept)"); };
    mutateBtn.setTooltip (bthelp::helpFor ("ui.mutate"));
    mutateBtn.onClick = [this] { proc.noteUserActivity(); proc.mutate(); flash ("New seed: " + String (proc.getInt ("seed"))); };
    help.setTooltip (bthelp::helpFor ("ui.help"));
    help.setClickingTogglesState (true);
    help.onClick = [this] { setHelp (help.getToggleState()); };
    midiBtn.onMessage = [this] (const String& s) { flash (s); };
    activitySpy.onDown = [this] { proc.noteUserActivity(); };
    message.setFont (pal::font (14.0f, true));
    message.setColour (Label::textColourId, pal::gold);
    message.setJustificationType (Justification::centredRight);
    barInfo.setFont (pal::font (14.0f, true));
    barInfo.setColour (Label::textColourId, pal::dim.brighter (0.2f));
    barInfo.setJustificationType (Justification::centredLeft);

    // style
    styleBox.addItemList (b34t::styleNames(), 1);
    styleBox.setTooltip (bthelp::helpFor ("style"));
    styleBox.onChange = [this]
    {
        const int s = styleBox.getSelectedItemIndex();
        if (s >= 0 && s != proc.getInt ("style")) { proc.noteUserActivity(); proc.selectStyle (s, 0); proc.setPresetInfo (bt::styleAt (s).name, -1); }
    };
    for (int i = 0; i < bt::kMaxSisters; ++i)
    {
        auto* b = sisterBtns.add (new TextButton());
        b->setTooltip (bthelp::helpFor ("ui.sister"));
        b->onClick = [this, i] { proc.noteUserActivity(); proc.selectStyle (proc.getInt ("style"), i); };
        content.addAndMakeVisible (b);
    }
    // meter groupings
    for (auto* te : { &groupsA, &groupsB })
    {
        te->setTooltip (bthelp::helpFor ("ui.groups"));
        te->setTextToShowWhenEmpty ("auto", pal::dim);
        te->setFont (pal::font (15.0f, true));
        te->setJustification (Justification::centredLeft);
        te->setIndents (8, 6);
    }
    groupsA.onReturnKey = [this] { applyGroups (false); };
    groupsA.onFocusLost = [this] { applyGroups (false); };
    groupsB.onReturnKey = [this] { applyGroups (true); };
    groupsB.onFocusLost = [this] { applyGroups (true); };
    groupsA.setText (proc.getGroups (false), false);
    groupsB.setText (proc.getGroups (true), false);

    // grid
    viewPattern.setTooltip (bthelp::helpFor ("ui.view"));
    viewPlaying.setTooltip (bthelp::helpFor ("ui.view"));
    viewPattern.onClick = [this] { grid.playingView = false; grid.refreshPatterns(); };
    viewPlaying.onClick = [this] { grid.playingView = true; grid.repaint(); };
    grid.onMessage = [this] (const String& s) { flash (s); };
    grid.onSelect = [this] (int r) { selectRole (r); };
    rolePanel.onMessage = [this] (const String& s) { flash (s); };
    for (int r = 0; r < bt::kRoles; ++r)
    {
        auto* h = headers.add (new RoleHeader (p, r));
        h->onSelect = [this] (int role) { selectRole (role); };
        h->onMessage = [this] (const String& s) { flash (s); };
        content.addAndMakeVisible (h);
    }

    for (Component* c : std::initializer_list<Component*> {
             &logo, &presetBtn, &prev, &next, &save, &undoBtn, &redoBtn, &play, &sync, &bpm, &randAll, &midiBtn, &help, &out,
             &styleBox, &seed, &mutateBtn, &variation, &busy, &fills, &swing, &humanize, &phrase,
             &numA, &denA, &numB, &denB, &barsA, &barsB, &groupsA, &groupsB, &abOn, &bpmB, &speedB, &barInfo,
             &viewPattern, &viewPlaying, &grid, &rolePanel, &message })
        content.addAndMakeVisible (c);

    content.addMouseListener (&activitySpy, true);
    setWantsKeyboardFocus (true);
    layout();
    selectRole (0);
    help.setToggleState (BtSettings::helpTips(), dontSendNotification);
    setHelp (help.getToggleState());

    setResizable (true, true);
    getConstrainer()->setFixedAspectRatio ((double) W / H);
    setResizeLimits (W * 6 / 10, H * 6 / 10, W * 15 / 10, H * 15 / 10);
    setSize (roundToInt (W * savedScale), roundToInt (H * savedScale));
    sizeReady = true;
    timerCallback();
    startTimerHz (30);
}

BtEditor::~BtEditor()
{
    stopTimer();
    content.removeMouseListener (&activitySpy);
    tips.reset();
    content.setLookAndFeel (nullptr);
}

void BtEditor::layout()
{
    // ---- top bar
    auto bar = Rectangle<int> (12, 8, W - 24, 52);
    auto btn = [&] (Component& c, int w, int gap = 6, int h = 38) { c.setBounds (bar.removeFromLeft (w).withSizeKeepingCentre (w, h)); bar.removeFromLeft (gap); };
    btn (logo, 96, 12);
    btn (prev, 32, 4); btn (presetBtn, 250, 4); btn (next, 32, 8); btn (save, 56, 12);
    btn (undoBtn, 34, 4); btn (redoBtn, 34, 20);
    btn (sync, 120, 6); btn (play, 64, 6); btn (bpm, 112, 20, 34);
    btn (randAll, 96, 8); btn (midiBtn, 116, 8, 42);
    help.setBounds (bar.removeFromRight (38).withSizeKeepingCentre (38, 38)); bar.removeFromRight (10);
    out.setBounds (bar.removeFromRight (72).withSizeKeepingCentre (72, 56));

    // ---- areas
    styleArea = { 12, 70, 396, 420 };
    meterArea = { 12, 500, 396, H - 12 - 500 };
    gridArea = { 420, 70, W - 12 - 420, 490 };
    roleArea = { 420, 570, W - 12 - 420, H - 12 - 570 };

    {
        auto r = styleArea.reduced (14, 0).withTrimmedTop (34);
        styleBox.setBounds (r.removeFromTop (36)); r.removeFromTop (8);
        auto sb = r.removeFromTop (32);
        const int bw = (sb.getWidth() - 3 * 6) / 4;
        for (auto* b : sisterBtns) { b->setBounds (sb.removeFromLeft (bw)); sb.removeFromLeft (6); }
        r.removeFromTop (12);
        auto sr = r.removeFromTop (34);
        sr.removeFromLeft (52); // "SEED"
        seed.setBounds (sr.removeFromLeft (140)); sr.removeFromLeft (10);
        mutateBtn.setBounds (sr.removeFromLeft (110));
        r.removeFromTop (14);
        auto k1 = r.removeFromTop (100);
        const int kw = k1.getWidth() / 3;
        for (auto* k : { &variation, &busy, &fills }) k->setBounds (k1.removeFromLeft (kw).reduced (6, 0));
        r.removeFromTop (12);
        auto k2 = r.removeFromTop (100);
        for (auto* k : { &swing, &humanize }) k->setBounds (k2.removeFromLeft (kw).reduced (6, 0));
        phrase.setBounds (k2.removeFromLeft (kw).reduced (6, 0).withTrimmedTop (28).withHeight (32));
    }
    {
        auto r = meterArea.reduced (14, 0).withTrimmedTop (34);
        auto sig = [] (Rectangle<int> row, NumBox& n, NumBox& d, TextEditor& grp)
        {
            row.removeFromLeft (64);
            n.setBounds (row.removeFromLeft (96)); row.removeFromLeft (22);
            d.setBounds (row.removeFromLeft (96)); row.removeFromLeft (14);
            grp.setBounds (row);
        };
        sig (r.removeFromTop (34), numA, denA, groupsA);
        r.removeFromTop (14);
        abOn.setBounds (r.removeFromTop (32).removeFromLeft (170));
        r.removeFromTop (12);
        sig (r.removeFromTop (34), numB, denB, groupsB);
        r.removeFromTop (12);
        auto bars = r.removeFromTop (48);
        bars.removeFromLeft (64);
        barsA.setBounds (bars.removeFromLeft (120)); bars.removeFromLeft (22);
        barsB.setBounds (bars.removeFromLeft (120));
        r.removeFromTop (8);
        auto k = r.removeFromTop (100);
        bpmB.setBounds (k.removeFromLeft (100));
        speedB.setBounds (bpmB.getBounds());
        k.removeFromLeft (10);
        barInfo.setBounds (k.withSizeKeepingCentre (k.getWidth(), 50));
    }
    {
        auto h = gridArea.reduced (14, 0).withTrimmedTop (6).removeFromTop (30);
        h.removeFromLeft (70);
        viewPattern.setBounds (h.removeFromLeft (96)); h.removeFromLeft (4);
        viewPlaying.setBounds (h.removeFromLeft (96)); h.removeFromLeft (14);
        message.setBounds (h);
        auto rows = gridArea.reduced (12, 0).withTrimmedTop (44).withTrimmedBottom (10);
        auto left = rows.removeFromLeft (222);
        rows.removeFromLeft (8);
        const int rh = left.getHeight() / bt::kRoles;
        for (auto* hd : headers) hd->setBounds (left.removeFromTop (rh));
        grid.setBounds (rows.withHeight (rh * bt::kRoles));
    }
    rolePanel.setBounds (roleArea);
}

void BtEditor::paintContent (Graphics& g)
{
    g.fillAll (pal::bg);
    auto section = [&] (Rectangle<int> r, const String& title, Colour c)
    {
        g.setColour (pal::panel); g.fillRoundedRectangle (r.toFloat(), 10.0f);
        g.setColour (pal::border); g.drawRoundedRectangle (r.toFloat().reduced (0.5f), 10.0f, 1.0f);
        g.setColour (c); g.setFont (pal::font (14.0f, true));
        g.drawText (title, r.getX() + 14, r.getY() + 8, 300, 22, Justification::centredLeft);
    };
    section (styleArea, "STYLE", pal::accent);
    section (meterArea, "METER", pal::teal);
    section (gridArea, "GRID", pal::gold);
    g.setColour (pal::dim.brighter (0.3f)); g.setFont (pal::font (12.0f, true));
    g.drawText ("SEED", seed.getX() - 52, seed.getY(), 50, seed.getHeight(), Justification::centredLeft);
    g.drawText ("PHRASE", phrase.getX(), phrase.getY() - 18, 100, 14, Justification::centredLeft);
    g.drawText ("START", numA.getX() - 64, numA.getY(), 60, numA.getHeight(), Justification::centredLeft);
    g.drawText ("B", numB.getX() - 64, numB.getY(), 60, numB.getHeight(), Justification::centredLeft);
    g.drawText ("SWITCH", barsA.getX() - 64, barsA.getY() + 14, 60, barsA.getHeight() - 14, Justification::centredLeft);
    g.setFont (pal::font (20.0f, true)); g.setColour (pal::dim);
    g.drawText ("/", numA.getRight(), numA.getY(), 22, numA.getHeight(), Justification::centred);
    g.drawText ("/", numB.getRight(), numB.getY(), 22, numB.getHeight(), Justification::centred);
    if (! abOn.getToggleState())
    {
        g.setColour (pal::panel.withAlpha (0.6f));
        g.fillRect (Rectangle<int> (meterArea.getX() + 2, numB.getY() - 4, meterArea.getWidth() - 4, barsB.getBottom() - numB.getY() + 8));
    }
}

void BtEditor::paint (Graphics& g) { g.fillAll (pal::bg); }

void BtEditor::resized()
{
    const float scale = (float) getWidth() / (float) W;
    content.setTransform (AffineTransform::scale (scale));
    if (sizeReady) proc.editorScale = scale;
}

void BtEditor::selectRole (int role)
{
    selectedRole = jlimit (0, bt::kRoles - 1, role);
    for (int r = 0; r < headers.size(); ++r)
        if (headers[r]->selected != (r == selectedRole)) { headers[r]->selected = r == selectedRole; headers[r]->repaint(); }
    rolePanel.setRole (selectedRole);
}

void BtEditor::setHelp (bool on)
{
    if (on && tips == nullptr) tips = std::make_unique<TooltipWindow> (this, 450);
    if (! on) tips.reset();
    BtSettings::setHelpTips (on);
}

void BtEditor::flash (const String& s)
{
    message.setText (s, dontSendNotification);
    messageTicks = 150;
}

void BtEditor::applyGroups (bool b)
{
    auto& te = b ? groupsB : groupsA;
    if (te.getText().trim() == proc.getGroups (b)) return;
    proc.noteUserActivity();
    if (! proc.setGroups (b, te.getText()))
        flash ("That grouping doesn't add up to " + String (proc.getInt (b ? "sigNumB" : "sigNumA")) + ": automatic grouping is used");
}

void BtEditor::refreshStyle()
{
    const int s = proc.getInt ("style"), k = proc.getInt ("sister");
    if (s != shownStyle || k != shownSister)
    {
        shownStyle = s; shownSister = k;
        styleBox.setSelectedItemIndex (s, dontSendNotification);
        const auto names = proc.sisterNames();
        for (int i = 0; i < sisterBtns.size(); ++i)
        {
            sisterBtns[i]->setVisible (i < names.size());
            sisterBtns[i]->setButtonText (names[i]);
            sisterBtns[i]->setToggleState (i == k, dontSendNotification);
        }
        grid.refreshPatterns();
    }
}

void BtEditor::timerCallback()
{
    refreshStyle();
    for (auto* h : headers) h->tick();
    grid.tick();
    rolePanel.tick();
    const int v = proc.stateVersion.load();
    if (v != seenVersion)
    {
        seenVersion = v;
        const auto& fp = BtProcessor::factoryPresets();
        const int fi = proc.factoryIndex;
        presetBtn.setButtonText (fi >= 0 && fi < (int) fp.size() ? fp[(size_t) fi].category + " / " + fp[(size_t) fi].name : proc.getPresetName());
        for (auto* h : headers) h->refresh();
        grid.refreshPatterns();
        if (! groupsA.hasKeyboardFocus (true)) groupsA.setText (proc.getGroups (false), false);
        if (! groupsB.hasKeyboardFocus (true)) groupsB.setText (proc.getGroups (true), false);
        midiBtn.repaint();
    }
    groupsA.setColour (TextEditor::outlineColourId, proc.groupsValid (false) ? pal::border : pal::warn);
    groupsB.setColour (TextEditor::outlineColourId, proc.groupsValid (true) ? pal::border : pal::warn);
    const bool free = proc.getInt ("sync") == 1;
    play.setEnabled (free); play.setAlpha (free ? 1.0f : 0.35f);
    bpm.setEnabled (free); bpm.setAlpha (free ? 1.0f : 0.35f);
    bpmB.setVisible (free); speedB.setVisible (! free);
    const bool ab = proc.getInt ("abOn") == 1;
    for (Component* c : std::initializer_list<Component*> { &numB, &denB, &groupsB, &barsA, &barsB, &bpmB, &speedB })
    {
        c->setEnabled (ab);
        c->setAlpha (ab ? 1.0f : 0.4f);
    }
    viewPattern.setToggleState (! grid.playingView, dontSendNotification);
    viewPlaying.setToggleState (grid.playingView, dontSendNotification);
    {
        const int64_t b = proc.playingBar.load();
        String info;
        if (b < 0) info = free ? "Stopped: press Play" : "Waiting for FL's transport";
        else
        {
            const bool isB = proc.playingB.load();
            info = "Bar " + String (b + 1) + "   " + (isB ? "B  " + String (proc.getInt ("sigNumB")) + "/" + String (proc.getInt ("sigDenB"))
                                                      : (ab ? "A  " : "") + String (proc.getInt ("sigNumA")) + "/" + String (proc.getInt ("sigDenA")));
        }
        if (barInfo.getText() != info) barInfo.setText (info, dontSendNotification);
    }
    if (auto m = proc.takeMessage(); m.isNotEmpty()) flash (m);
    if (messageTicks > 0 && --messageTicks == 0) message.setText ({}, dontSendNotification);
    undoBtn.setEnabled (proc.canUndo());
    redoBtn.setEnabled (proc.canRedo());
}

void BtEditor::doUndo (bool redo)
{
    const bool done = redo ? proc.redo() : proc.undo();
    if (! done) flash (redo ? "Nothing to redo" : "Nothing to undo");
    for (auto* h : headers) h->refresh();
    grid.refreshPatterns();
    timerCallback();
}

bool BtEditor::keyPressed (const KeyPress& k)
{
    const auto mods = k.getModifiers();
    if (! mods.isCommandDown()) return false;
    const int c = k.getKeyCode();
    if ((c == 'Z' || c == 'z') && mods.isShiftDown()) { doUndo (true); return true; }
    if (c == 'Z' || c == 'z') { doUndo (false); return true; }
    if (c == 'Y' || c == 'y') { doUndo (true); return true; }
    return false;
}

// ------------------------------------------------------------ menus
void BtEditor::showLogoMenu()
{
    PopupMenu m;
    m.addSectionHeader ("B34T");
    m.addItem (1, "Help tips on hover", true, help.getToggleState());
    m.addItem (2, "Open new windows at this size");
    m.addItem (3, "Reset window size");
    m.addItem (4, "Open the B34T folder (presets, MIDI, settings)");
    Component::SafePointer<BtEditor> safe (this);
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (&logo), [safe] (int r) { if (safe != nullptr) safe->handleLogoMenu (r); });
}

void BtEditor::handleLogoMenu (int r)
{
    if (r == 1) { help.setToggleState (! help.getToggleState(), dontSendNotification); setHelp (help.getToggleState()); }
    else if (r == 2) { BtSettings::setDefaultScale ((float) getWidth() / (float) W); flash ("New windows will open at this size"); }
    else if (r == 3) setSize (W, H);
    else if (r == 4) { BtSettings::folder().createDirectory(); BtSettings::folder().startAsProcess(); }
}

void BtEditor::showPresetMenu()
{
    PopupMenu m;
    const auto& fp = BtProcessor::factoryPresets();
    StringArray cats;
    for (auto& f : fp) cats.addIfNotAlreadyThere (f.category);
    for (auto& c : cats)
    {
        PopupMenu sub;
        for (int i = 0; i < (int) fp.size(); ++i)
            if (fp[(size_t) i].category == c) sub.addItem (1 + i, fp[(size_t) i].name, true, i == proc.factoryIndex);
        m.addSubMenu (c, sub);
    }
    const auto files = BtSettings::presetsFolder().findChildFiles (File::findFiles, false, "*.b34t");
    PopupMenu user;
    for (int i = 0; i < files.size(); ++i) user.addItem (1000 + i, files[i].getFileNameWithoutExtension());
    if (files.isEmpty()) user.addItem (999, "(none yet: use Save)", false);
    m.addSeparator();
    m.addSubMenu ("Your presets", user);
    m.addItem (900, "Reset everything to defaults");
    Component::SafePointer<BtEditor> safe (this);
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (&presetBtn),
                     [safe, files] (int r) { if (safe != nullptr) safe->handlePresetMenu (r, files); });
}

void BtEditor::handlePresetMenu (int r, const Array<File>& files)
{
    if (r == 0) return;
    proc.noteUserActivity();
    if (r >= 1000 && r - 1000 < files.size()) { if (! proc.loadUserPreset (files[r - 1000])) flash ("Couldn't read that preset"); }
    else if (r == 900) { proc.resetToDefaults(); proc.setPresetInfo ("Init", -1); }
    else if (r >= 1 && r < 900) proc.applyFactoryPreset (r - 1);
}

void BtEditor::stepPreset (int delta)
{
    proc.noteUserActivity();
    const int n = (int) BtProcessor::factoryPresets().size();
    const int fi = proc.factoryIndex.load();
    const int cur = fi < 0 ? (delta > 0 ? -1 : 0) : fi;
    proc.applyFactoryPreset (((cur + delta) % n + n) % n);
}

void BtEditor::askPresetName()
{
    auto* w = new AlertWindow ("Save preset", "Name your preset:", MessageBoxIconType::NoIcon);
    w->setLookAndFeel (&look);
    w->addTextEditor ("name", proc.getPresetName() == "Init" ? String() : proc.getPresetName());
    w->addButton ("Save", 1, KeyPress (KeyPress::returnKey));
    w->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));
    Component::SafePointer<BtEditor> safe (this);
    w->enterModalState (true, ModalCallbackFunction::create ([safe, w] (int r)
                        {
                            const auto name = w->getTextEditorContents ("name");
                            w->setLookAndFeel (nullptr);
                            if (safe != nullptr && r == 1) safe->savePresetNamed (name);
                        }), true);
}

void BtEditor::savePresetNamed (const String& name)
{
    flash (proc.saveUserPreset (name) ? "Saved " + name : "Couldn't save that name");
}
