#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

// Multinome's look: a monome grid on a dark desk. Warm near-black panels,
// quiet lowercase labels, and amber pads that glow with the grid's 16 LED
// levels, so the screen shows exactly what the hardware shows.

namespace ui
{
namespace colours
{
    const juce::Colour background { 0xff121110 };
    const juce::Colour panel      { 0xff1a1917 };
    const juce::Colour raised     { 0xff24221f };
    const juce::Colour line       { 0xff302d29 };
    const juce::Colour text       { 0xffe6e0d4 };
    const juce::Colour dim        { 0xff8c867a };
    const juce::Colour faint      { 0xff4c4842 };
    const juce::Colour amber      { 0xffffb02e };
    const juce::Colour hot        { 0xffffdc80 };   // the brightest pads burn towards yellow
    const juce::Colour padOff     { 0xff272420 };
    const juce::Colour ember      { 0xff6e400c };   // the dimmest lit level
    const juce::Colour onAmber    { 0xff1c1206 };
    const juce::Colour alert      { 0xffe2654c };
} // namespace colours

juce::Font font (float height, bool bold = false);

// Pad colour for an LED level 0-15.
juce::Colour padColour (int level);
// A rounded pad with a soft glow for bright levels.
void drawPad (juce::Graphics&, juce::Rectangle<float>, int level);

// A section panel with a small lowercase title.
void drawSection (juce::Graphics&, juce::Rectangle<float>, const juce::String& title = {});

class Look : public juce::LookAndFeel_V4
{
public:
    Look();

    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool over, bool down) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool over, bool down) override;
    void drawPopupMenuBackground (juce::Graphics&, int w, int h) override;
    void fillTextEditorBackground (juce::Graphics&, int w, int h, juce::TextEditor&) override;
    void drawTextEditorOutline (juce::Graphics&, int w, int h, juce::TextEditor&) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float min, float max,
                           juce::Slider::SliderStyle, juce::Slider&) override;
    void drawCallOutBoxBackground (juce::CallOutBox&, juce::Graphics&, const juce::Path&, juce::Image&) override;
    void drawScrollbar (juce::Graphics&, juce::ScrollBar&, int x, int y, int w, int h, bool vertical, int thumbPos,
                        int thumbSize, bool over, bool down) override;
    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    juce::Font getLabelFont (juce::Label&) override;
    juce::Font getPopupMenuFont() override;
    juce::Font getAlertWindowTitleFont() override;
    juce::Font getAlertWindowMessageFont() override;
    juce::Font getAlertWindowFont() override;
    juce::Label* createSliderTextBox (juce::Slider&) override;
};

// A label in the panels' style.
std::unique_ptr<juce::Label> makeLabel (const juce::String& text, float size = 12.0f, juce::Colour c = colours::dim);
} // namespace ui
