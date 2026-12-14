#pragma once
#include "PluginProcessor.h"
#include "HelpText.h"

// ============================================================ look
namespace pal
{
const juce::Colour bg { 0xff0f0e0d }, panel { 0xff191715 }, panelHi { 0xff24211e }, border { 0xff3a342e },
    text { 0xfff3ece4 }, dim { 0xff9a9086 }, accent { 0xffff7a3d }, gold { 0xffffc84a }, teal { 0xff4fd1c5 },
    track { 0xff2c2824 }, warn { 0xffff5a6a }, cell { 0xff211e1b };
inline juce::Font font (float h, bool bold = false) { return juce::Font (juce::FontOptions (h, bold ? juce::Font::bold : juce::Font::plain)); }
juce::Colour roleColour (int role);
}

class BtLook : public juce::LookAndFeel_V4
{
public:
    BtLook();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool highlighted, bool down) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override { return pal::font (15.0f, true); }
    juce::Font getPopupMenuFont() override { return pal::font (16.0f); }
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return pal::font (14.5f, true); }
    juce::Font getLabelFont (juce::Label& l) override { return l.getFont(); }
};

// ============================================================ parameter-bound controls
class Knob : public juce::Component
{
public:
    Knob (juce::AudioProcessorValueTreeState&, const juce::String& id, const juce::String& label, int colour = 0);
    void resized() override;
    juce::Slider slider;
    juce::Label name;
    const juce::String paramId;
private:
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
};

// a number you can type, or drag / step with the arrows
class NumBox : public juce::Component
{
public:
    NumBox (juce::AudioProcessorValueTreeState&, const juce::String& id, const juce::String& label = {});
    void resized() override;
    juce::Slider slider;
    juce::Label name;
private:
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
};

class ParamToggle : public juce::ToggleButton
{
public:
    ParamToggle (juce::AudioProcessorValueTreeState&, const juce::String& id, const juce::String& text);
private:
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> att;
};

class Segmented : public juce::Component
{
public:
    Segmented (juce::AudioProcessorValueTreeState&, const juce::String& id);
    void resized() override;
    juce::OwnedArray<juce::TextButton> buttons;
private:
    void show (int index);
    std::unique_ptr<juce::ParameterAttachment> att;
};

class ParamCombo : public juce::ComboBox
{
public:
    ParamCombo (juce::AudioProcessorValueTreeState&, const juce::String& id);
private:
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> att;
};

class UndoArrowButton : public juce::Button
{
public:
    explicit UndoArrowButton (bool redoArrow) : juce::Button (redoArrow ? "Redo" : "Undo"), isRedo (redoArrow) {}
    void paintButton (juce::Graphics&, bool over, bool down) override;
private:
    bool isRedo;
};

// drag the groove out as MIDI; click for options
class MidiDragButton : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit MidiDragButton (BtProcessor&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void showMenu();
    void handleMenu (int result);
    std::function<void (const juce::String&)> onMessage;
private:
    BtProcessor& proc;
    bool dragging = false, over = false;
};

// ============================================================ the role rows
class RoleHeader : public juce::Component, public juce::FileDragAndDropTarget, public juce::SettableTooltipClient
{
public:
    RoleHeader (BtProcessor&, int role);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray&, int, int) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dragOver = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override { dragOver = false; repaint(); }
    void refresh();
    void tick();
    bool selected = false;
    std::function<void (int)> onSelect;
    std::function<void (const juce::String&)> onMessage;
private:
    BtProcessor& proc;
    const int role;
    ParamToggle mute, solo;
    juce::StringArray names;
    bool dragOver = false, custom = false;
    int poly = 0, seenFlash = 0;
    float flash = 0.0f;
};

class GridView : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit GridView (BtProcessor&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void tick();
    void refreshPatterns();
    void showCellMenu (int role, int cell);
    void handleCellMenu (int role, int cell, int result);
    bool playingView = false;
    std::function<void (const juce::String&)> onMessage;
    std::function<void (int)> onSelect;
private:
    int rowAt (float y) const;
    int cellAt (int role, float x) const;
    void setCell (int role, int cell, int level);
    BtProcessor& proc;
    std::array<bt::RolePattern, bt::kRoles> pats {};
    std::array<int, bt::kRoles> polyMode {};
    UiBar bar;
    bool haveBar = false;
    int64_t shownBar = -2;
    float shownPhase = -2.0f;
    int paintRole = -1, paintLevel = 0, lastPaintCell = -1;
};

// the selected role's settings
class RolePanel : public juce::Component
{
public:
    explicit RolePanel (BtProcessor&);
    void setRole (int role);
    int getRole() const { return role; }
    void paint (juce::Graphics&) override;
    void resized() override;
    void tick();
    void openLoadDialog();
    void filesChosen (const juce::Array<juce::File>&);
    std::function<void (const juce::String&)> onMessage;
private:
    BtProcessor& proc;
    int role = -1;
    std::unique_ptr<Knob> level, pan, tune, decay, vary, steps, hits, rot, span;
    std::unique_ptr<Segmented> out, poly;
    std::unique_ptr<ParamCombo> pick, rate;
    juce::TextButton load { "Load" }, clear { "Clear" }, backToStyle { "Back to style" }, audition { "Play" };
    std::unique_ptr<juce::FileChooser> chooser;
    juce::String soundText;
};

// ============================================================ editor
class BtEditor : public juce::AudioProcessorEditor, public juce::DragAndDropContainer, private juce::Timer
{
public:
    static constexpr int W = 1320;
    static constexpr int H = 860;

    explicit BtEditor (BtProcessor&);
    ~BtEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;
    juce::Component& getContent() { return content; }
    void selectRole (int role);

private:
    struct Content : juce::Component
    {
        std::function<void (juce::Graphics&)> painter;
        void paint (juce::Graphics& g) override { if (painter) painter (g); }
    };
    void layout();
    void paintContent (juce::Graphics&);
    void timerCallback() override;
    void setHelp (bool on);
    void showLogoMenu();
    void handleLogoMenu (int result);
    void showPresetMenu();
    void handlePresetMenu (int result, const juce::Array<juce::File>& files);
    void stepPreset (int delta);
    void askPresetName();
    void savePresetNamed (const juce::String&);
    void flash (const juce::String&);
    void doUndo (bool redo);
    void refreshStyle();
    void applyGroups (bool b);

    BtProcessor& proc;
    BtLook look;
    Content content;
    // top bar
    juce::TextButton logo { "B34T" }, presetBtn, prev { "<" }, next { ">" }, save { "Save" }, help { "?" }, randAll { "Rand All" };
    UndoArrowButton undoBtn { false }, redoBtn { true };
    ParamToggle play;
    Segmented sync;
    NumBox bpm;
    MidiDragButton midiBtn;
    Knob out;
    // style
    juce::ComboBox styleBox;
    juce::OwnedArray<juce::TextButton> sisterBtns;
    NumBox seed;
    juce::TextButton mutateBtn { "Mutate" };
    Knob variation, busy, fills, swing, humanize;
    ParamCombo phrase;
    // meter
    NumBox numA, denA, numB, denB, barsA, barsB;
    juce::TextEditor groupsA, groupsB;
    ParamToggle abOn;
    Knob bpmB, speedB;
    juce::Label barInfo;
    // grid
    juce::TextButton viewPattern { "Pattern" }, viewPlaying { "Playing" };
    juce::OwnedArray<RoleHeader> headers;
    GridView grid;
    RolePanel rolePanel;

    juce::Label message;
    struct ActivitySpy : juce::MouseListener
    {
        std::function<void()> onDown;
        void mouseDown (const juce::MouseEvent&) override { if (onDown) onDown(); }
    } activitySpy;
    std::unique_ptr<juce::TooltipWindow> tips;
    bool sizeReady = false;
    int seenVersion = -1, messageTicks = 0, shownStyle = -1, shownSister = -1, selectedRole = 0;
    juce::Rectangle<int> styleArea, meterArea, gridArea, roleArea;
};
