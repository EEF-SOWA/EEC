#include "EecLookAndFeel.h"

namespace eec::ui
{
Look::Look()
{
    setColourScheme (juce::LookAndFeel_V4::getDarkColourScheme());
    setColour (juce::Label::textColourId, col::creamDim);
    setColour (juce::Slider::rotarySliderFillColourId, col::amber);
    setColour (juce::Slider::rotarySliderOutlineColourId, col::hair);
    setColour (juce::Slider::textBoxTextColourId, col::cream);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::PopupMenu::backgroundColourId, col::panelHi);
    setColour (juce::PopupMenu::textColourId, col::cream);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, col::red.withAlpha (0.75f));
    setColour (juce::TooltipWindow::backgroundColourId, col::panelHi);
    setColour (juce::TooltipWindow::textColourId, col::cream);
}

juce::Font Look::silk (float height, float kerning)
{
    juce::Font f { juce::FontOptions (height, juce::Font::bold) };
    f.setExtraKerningFactor (kerning);
    return f;
}

void Look::drawRaisedFace (juce::Graphics& g, juce::Rectangle<float> r, float corner, bool pressed)
{
    juce::ColourGradient grad (col::panelHi.brighter (0.06f), r.getTopLeft(),
                               col::panel.darker (0.25f), r.getBottomLeft(), false);
    if (pressed)
        grad = juce::ColourGradient (col::groove, r.getTopLeft(),
                                     col::panelHi.darker (0.30f), r.getBottomLeft(), false);
    g.setGradientFill (grad);
    g.fillRoundedRectangle (r, corner);

    g.setColour (pressed ? juce::Colours::black.withAlpha (0.55f)
                         : juce::Colours::white.withAlpha (0.06f));
    g.drawRoundedRectangle (r.reduced (0.5f), corner, 1.0f);
}

void Look::drawWell (juce::Graphics& g, juce::Rectangle<float> r, float corner)
{
    g.setColour (col::groove);
    g.fillRoundedRectangle (r, corner);
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.drawRoundedRectangle (r.reduced (0.5f), corner, 1.0f);
    g.setColour (juce::Colours::white.withAlpha (0.05f));
    g.drawLine (r.getX() + corner, r.getBottom() - 1.0f, r.getRight() - corner, r.getBottom() - 1.0f, 1.0f);
}

void Look::drawTickRing (juce::Graphics& g, juce::Point<float> centre, float radius, int ticks) const
{
    constexpr float startAngle = juce::MathConstants<float>::pi * 1.25f;   // 225 deg
    constexpr float endAngle   = juce::MathConstants<float>::pi * 2.75f;   // 495 deg

    for (int i = 0; i < ticks; ++i)
    {
        const float t = ticks > 1 ? (float) i / (float) (ticks - 1) : 0.0f;
        const float angle = startAngle + t * (endAngle - startAngle);
        const bool major = (i % 5) == 0;
        const float inner = radius - (major ? 4.5f : 2.5f);
        const juce::Point<float> dir { std::sin (angle), -std::cos (angle) };
        g.setColour (major ? col::creamDim : col::creamFaint);
        g.drawLine ({ centre + dir * inner, centre + dir * radius }, major ? 1.4f : 1.0f);
    }
}

void Look::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                             float pos, float rotaryStartAngle, float rotaryEndAngle,
                             juce::Slider& slider)
{
    auto area = juce::Rectangle<float> ((float) x, (float) y, (float) width, (float) height).reduced (1.0f);
    const float radius = juce::jmin (area.getWidth(), area.getHeight()) * 0.5f;
    const auto centre = area.getCentre();
    const float angle = rotaryStartAngle + juce::jlimit (0.0f, 1.0f, pos) * (rotaryEndAngle - rotaryStartAngle);

    const auto accent = slider.getProperties().contains ("accent")
                            ? juce::Colour ((juce::uint32) (int) slider.getProperties()["accent"])
                            : col::amber;

    drawTickRing (g, centre, radius * 0.97f, 11);

    // Value arc sits just inside the tick ring.
    const float arcRadius = radius * 0.86f;
    juce::Path arc;
    arc.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f,
                       rotaryStartAngle, angle, true);
    g.setColour (accent.withAlpha (0.85f));
    g.strokePath (arc, juce::PathStrokeType (2.4f, juce::PathStrokeType::curved,
                                             juce::PathStrokeType::rounded));

    const float bodyR = radius * 0.66f;
    // Turned cap: one light from the upper left, consistent on every knob.
    juce::ColourGradient body (col::panelHi.brighter (0.22f),
                               centre.translated (-bodyR * 0.45f, -bodyR * 0.55f),
                               col::groove.brighter (0.10f),
                               centre.translated (bodyR * 0.55f, bodyR * 0.65f), true);
    g.setGradientFill (body);
    g.fillEllipse (centre.x - bodyR, centre.y - bodyR, bodyR * 2.0f, bodyR * 2.0f);

    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.drawEllipse (centre.x - bodyR, centre.y - bodyR, bodyR * 2.0f, bodyR * 2.0f, 1.2f);

    juce::Path rim;
    rim.addCentredArc (centre.x, centre.y, bodyR - 0.9f, bodyR - 0.9f, 0.0f,
                       juce::MathConstants<float>::pi * 1.05f,
                       juce::MathConstants<float>::pi * 1.95f, true);
    g.setColour (juce::Colours::white.withAlpha (0.13f));
    g.strokePath (rim, juce::PathStrokeType (1.0f));

    const juce::Point<float> dir { std::sin (angle), -std::cos (angle) };
    const auto pointerStart = centre + dir * (bodyR * 0.28f);
    const auto pointerEnd   = centre + dir * (bodyR * 0.94f);
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.drawLine ({ pointerStart.translated (0.6f, 0.7f), pointerEnd.translated (0.6f, 0.7f) }, 2.6f);
    g.setColour (col::cream);
    g.drawLine ({ pointerStart, pointerEnd }, 2.0f);
}

juce::Font Look::getLabelFont (juce::Label&)
{
    return silk (10.0f, 0.10f);
}

juce::Font Look::getPopupMenuFont()
{
    return juce::Font { juce::FontOptions (12.0f) };
}
} // namespace eec::ui

