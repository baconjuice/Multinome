#include "ui/Look.h"

namespace ui
{
juce::Font font (float height, bool bold)
{
#if JUCE_MAC
    const char* face = "Avenir Next";
    return juce::Font (juce::FontOptions().withName (face).withStyle (bold ? "Demi Bold" : "Medium").withHeight (height));
#else
    return juce::Font (juce::FontOptions().withHeight (height).withStyle (bold ? "Bold" : "Regular"));
#endif
}

juce::Colour padColour (int level)
{
    level = juce::jlimit (0, 15, level);
    if (level == 0)
        return colours::padOff;
    // a little gamma so low levels stay visible but distinct
    const float t = std::pow ((float) (level - 1) / 14.0f, 0.65f);
    auto c = colours::ember.interpolatedWith (colours::amber, t);
    if (level >= 11)
        c = c.interpolatedWith (colours::hot, (float) (level - 10) / 5.0f * 0.65f);
    return c;
}

void drawPad (juce::Graphics& g, juce::Rectangle<float> r, int level)
{
    const float corner = juce::jmax (2.0f, r.getWidth() * 0.16f);
    if (level >= 7)
    {
        const float a = (float) (level - 6) / 9.0f;
        for (int i = 4; i >= 1; --i)
        {
            g.setColour (colours::amber.withAlpha (0.1f * a));
            g.fillRoundedRectangle (r.expanded ((float) i * 2.2f), corner + (float) i * 2.2f);
        }
    }
    const auto c = padColour (level);
    if (level > 0)   // lit pads glow from the middle, like light through silicone
        g.setGradientFill (juce::ColourGradient (c.brighter (0.15f), r.getCentre(), c, r.getTopLeft(), true));
    else
        g.setColour (c);
    g.fillRoundedRectangle (r, corner);
    // a faint top highlight, like the silicone pads
    g.setColour (juce::Colours::white.withAlpha (level > 0 ? 0.16f : 0.03f));
    g.fillRoundedRectangle (r.withHeight (r.getHeight() * 0.35f).reduced (r.getWidth() * 0.12f, 1.0f).translated (0, 1.0f),
                            corner * 0.6f);
}

void drawSection (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& title)
{
    g.setColour (colours::panel);
    g.fillRoundedRectangle (r, 8.0f);
    g.setColour (colours::line);
    g.drawRoundedRectangle (r.reduced (0.5f), 8.0f, 1.0f);
    if (title.isNotEmpty())
    {
        g.setColour (colours::dim);
        g.setFont (font (11.5f, true));
        g.drawText (title.toLowerCase(), r.reduced (14.0f, 0).withHeight (26.0f).translated (0, 4.0f),
                    juce::Justification::centredLeft);
    }
}

std::unique_ptr<juce::Label> makeLabel (const juce::String& text, float size, juce::Colour c)
{
    auto l = std::make_unique<juce::Label> (juce::String(), text);
    l->setFont (font (size));
    l->setColour (juce::Label::textColourId, c);
    l->setJustificationType (juce::Justification::centredLeft);
    l->setInterceptsMouseClicks (false, false);
    return l;
}

// ---------------------------------------------------------------------------
Look::Look()
{
    using namespace colours;
    setColour (juce::ResizableWindow::backgroundColourId, background);
    setColour (juce::Label::textColourId, text);
    setColour (juce::TextButton::textColourOffId, text);
    setColour (juce::TextButton::textColourOnId, onAmber);
    setColour (juce::ComboBox::textColourId, text);
    setColour (juce::ComboBox::arrowColourId, dim);
    setColour (juce::PopupMenu::backgroundColourId, raised);
    setColour (juce::PopupMenu::textColourId, text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, amber);
    setColour (juce::PopupMenu::highlightedTextColourId, onAmber);
    setColour (juce::PopupMenu::headerTextColourId, dim);
    setColour (juce::TextEditor::textColourId, text);
    setColour (juce::TextEditor::highlightColourId, amber.withAlpha (0.35f));
    setColour (juce::TextEditor::highlightedTextColourId, text);
    setColour (juce::CaretComponent::caretColourId, amber);
    setColour (juce::ToggleButton::textColourId, text);
    setColour (juce::ToggleButton::tickColourId, amber);
    setColour (juce::Slider::textBoxTextColourId, text);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::ScrollBar::thumbColourId, faint);
    setColour (juce::TooltipWindow::backgroundColourId, raised);
    setColour (juce::TooltipWindow::textColourId, text);
    setColour (juce::TooltipWindow::outlineColourId, line);
    setColour (juce::AlertWindow::backgroundColourId, panel);
    setColour (juce::AlertWindow::textColourId, text);
    setColour (juce::AlertWindow::outlineColourId, line);
    setColour (juce::ListBox::backgroundColourId, panel);
}

void Look::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    const bool on = b.getToggleState();
    if (on)
    {
        for (int i = 3; i >= 1; --i)   // lit buttons glow like the pads
        {
            g.setColour (colours::amber.withAlpha (0.12f));
            g.fillRoundedRectangle (r.expanded ((float) i * 1.5f), 5.0f + (float) i * 1.5f);
        }
        g.setGradientFill (juce::ColourGradient (colours::hot.interpolatedWith (colours::amber, 0.45f), r.getTopLeft(),
                                                 colours::amber, r.getBottomLeft(), false));
    }
    else
    {
        juce::Colour top = down ? colours::line : colours::raised.brighter (over ? 0.4f : 0.25f);
        g.setGradientFill (juce::ColourGradient (top, r.getTopLeft(), down ? colours::line : colours::raised, r.getBottomLeft(), false));
    }
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (on ? colours::hot : (over ? colours::amber.withAlpha (0.85f) : colours::amber.withAlpha (0.4f)));
    g.drawRoundedRectangle (r, 5.0f, 1.0f);
}

void Look::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    g.setFont (getTextButtonFont (b, b.getHeight()));
    const auto c = b.getToggleState() ? colours::onAmber : b.findColour (juce::TextButton::textColourOffId);
    g.setColour (b.isEnabled() ? c : colours::faint);
    g.drawText (b.getButtonText(), b.getLocalBounds().reduced (4, 0), juce::Justification::centred, true);
}

void Look::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
    g.setColour (colours::raised);
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (box.isMouseOver (true) ? colours::faint : colours::line);
    g.drawRoundedRectangle (r, 5.0f, 1.0f);
    juce::Path p;
    const float cx = (float) w - 11.0f, cy = (float) h * 0.5f;
    p.startNewSubPath (cx - 3.5f, cy - 1.5f);
    p.lineTo (cx, cy + 2.0f);
    p.lineTo (cx + 3.5f, cy - 1.5f);
    g.setColour (box.isEnabled() ? colours::dim : colours::faint);
    g.strokePath (p, juce::PathStrokeType (1.4f));
}

void Look::positionComboBoxText (juce::ComboBox& box, juce::Label& l)
{
    l.setBounds (4, 0, box.getWidth() - 22, box.getHeight());
    l.setFont (getComboBoxFont (box));
}

void Look::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool over, bool)
{
    auto r = b.getLocalBounds().toFloat();
    auto sw = r.removeFromLeft (30.0f).withSizeKeepingCentre (26.0f, 14.0f);
    const bool on = b.getToggleState();
    g.setColour (on ? colours::amber : colours::padOff);
    g.fillRoundedRectangle (sw, 7.0f);
    g.setColour (over ? colours::faint : colours::line);
    g.drawRoundedRectangle (sw, 7.0f, 1.0f);
    auto knob = juce::Rectangle<float> (10.0f, 10.0f).withCentre ({ on ? sw.getRight() - 7.0f : sw.getX() + 7.0f, sw.getCentreY() });
    g.setColour (on ? colours::onAmber : colours::dim);
    g.fillEllipse (knob);
    g.setColour (b.isEnabled() ? colours::text : colours::faint);
    g.setFont (font (13.0f));
    g.drawText (b.getButtonText(), r.withTrimmedLeft (6.0f), juce::Justification::centredLeft, true);
}

void Look::drawPopupMenuBackground (juce::Graphics& g, int w, int h)
{
    g.fillAll (colours::raised);
    g.setColour (colours::line);
    g.drawRect (0, 0, w, h);
}

void Look::fillTextEditorBackground (juce::Graphics& g, int w, int h, juce::TextEditor&)
{
    g.setColour (colours::raised);
    g.fillRoundedRectangle (juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f), 5.0f);
}

void Look::drawTextEditorOutline (juce::Graphics& g, int w, int h, juce::TextEditor& e)
{
    g.setColour (e.hasKeyboardFocus (true) ? colours::amber : colours::line);
    g.drawRoundedRectangle (juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f), 5.0f, 1.0f);
}

void Look::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float,
                             juce::Slider::SliderStyle, juce::Slider& s)
{
    auto r = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (0.5f);
    g.setColour (colours::raised);
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (colours::amber.withAlpha (s.isEnabled() ? 0.85f : 0.3f));
    g.fillRoundedRectangle (r.withRight (juce::jmax (r.getX() + 4.0f, pos)), 5.0f);
    g.setColour (s.isMouseOverOrDragging() ? colours::faint : colours::line);
    g.drawRoundedRectangle (r, 5.0f, 1.0f);
}

juce::Label* Look::createSliderTextBox (juce::Slider& s)
{
    auto* l = LookAndFeel_V4::createSliderTextBox (s);
    l->setFont (font (13.0f, true));
    l->setColour (juce::Label::textColourId, colours::text);
    l->setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
    l->setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    l->setColour (juce::TextEditor::backgroundColourId, colours::raised);
    return l;
}

void Look::drawCallOutBoxBackground (juce::CallOutBox&, juce::Graphics& g, const juce::Path& path, juce::Image&)
{
    g.setColour (colours::panel);
    g.fillPath (path);
    g.setColour (colours::line);
    g.strokePath (path, juce::PathStrokeType (1.0f));
}

void Look::drawScrollbar (juce::Graphics& g, juce::ScrollBar&, int x, int y, int w, int h, bool vertical, int thumbPos,
                          int thumbSize, bool over, bool)
{
    auto t = vertical ? juce::Rectangle<int> (x + 3, thumbPos, w - 6, thumbSize)
                      : juce::Rectangle<int> (thumbPos, y + 3, thumbSize, h - 6);
    g.setColour (over ? colours::dim : colours::faint);
    g.fillRoundedRectangle (t.toFloat(), 3.0f);
}

juce::Font Look::getTextButtonFont (juce::TextButton&, int h) { return font (juce::jmin (14.0f, (float) h * 0.5f), true); }
juce::Font Look::getComboBoxFont (juce::ComboBox&) { return font (13.0f); }
juce::Font Look::getLabelFont (juce::Label& l) { return l.getFont(); }
juce::Font Look::getPopupMenuFont() { return font (14.0f); }
juce::Font Look::getAlertWindowTitleFont() { return font (16.0f, true); }
juce::Font Look::getAlertWindowMessageFont() { return font (14.0f); }
juce::Font Look::getAlertWindowFont() { return font (14.0f); }
} // namespace ui
