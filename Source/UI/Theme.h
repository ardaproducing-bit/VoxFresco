#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <BinaryData.h>

namespace vf::theme
{
const juce::Colour ink    { 0xff0d0b12 }, panel { 0xff16131d }, raised { 0xff221d2d },
                   line   { 0xff2e283c }, text  { 0xffeeebf7 }, muted  { 0xff928bab },
                   violet { 0xff9d6cff }, magenta { 0xffff4fb0 }, cyan { 0xff3fd9e8 }, red { 0xffff4d5e };

inline juce::Font font (float height, bool bold = false)
{
    static const auto regular  = juce::Typeface::createSystemTypefaceFor (BinaryData::BarlowRegular_ttf,
                                                                          BinaryData::BarlowRegular_ttfSize);
    static const auto semibold = juce::Typeface::createSystemTypefaceFor (BinaryData::BarlowSemiBold_ttf,
                                                                          BinaryData::BarlowSemiBold_ttfSize);
    return juce::Font (juce::FontOptions (bold ? semibold : regular).withHeight (height));
}

class LookAndFeel : public juce::LookAndFeel_V4
{
public:
    LookAndFeel()
    {
        setColour (juce::TextButton::buttonColourId, raised);
        setColour (juce::TextButton::buttonOnColourId, violet.darker (0.3f));
        setColour (juce::TextButton::textColourOffId, text);
        setColour (juce::TextButton::textColourOnId, juce::Colours::white);
        setColour (juce::Label::textColourId, text);
        setColour (juce::Slider::textBoxTextColourId, text);
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour (juce::ScrollBar::thumbColourId, line.brighter (0.4f));
        setColour (juce::TooltipWindow::backgroundColourId, raised);
        setColour (juce::TooltipWindow::textColourId, text);
        setColour (juce::TooltipWindow::outlineColourId, line);
    }
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return font (15.0f, true); }
    juce::Font getLabelFont (juce::Label& l) override { return font (l.getFont().getHeight()); }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                           float a0, float a1, juce::Slider&) override
    {
        const auto box = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (3.0f);
        const float r = juce::jmin (box.getWidth(), box.getHeight()) * 0.5f;
        const auto c = box.getCentre();
        const float angle = a0 + pos * (a1 - a0);
        auto arc = [&] (float to, juce::Colour colour)
        {
            juce::Path p;
            p.addCentredArc (c.x, c.y, r, r, 0.0f, a0, to, true);
            g.setColour (colour);
            g.strokePath (p, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        };
        arc (a1, line);
        arc (angle, violet);
        g.setColour (text);
        g.drawLine ({ c.getPointOnCircumference (r * 0.25f, angle), c.getPointOnCircumference (r * 0.7f, angle) }, 2.0f);
    }
};
}
