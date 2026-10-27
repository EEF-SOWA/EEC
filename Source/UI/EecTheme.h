#pragma once

#include <juce_graphics/juce_graphics.h>

namespace eec::ui
{
// Console palette: matte graphite plate, cream silkscreen, one red brand mark,
// amber for anything live. Values are deliberately high-contrast: this panel is
// read at a glance on a dark studio screen.
namespace col
{
    const juce::Colour desk        { 0xff0c0e11 };
    const juce::Colour panel       { 0xff191c21 };
    const juce::Colour panelHi     { 0xff252a31 };
    const juce::Colour groove      { 0xff090a0c };
    const juce::Colour hair        { 0xff3a4048 };
    const juce::Colour cream       { 0xfff2ecd9 };
    const juce::Colour creamDim    { 0xffb4b9c0 };
    const juce::Colour creamFaint  { 0xff7b8188 };
    const juce::Colour red         { 0xffd0503c };
    const juce::Colour amber       { 0xfff0ac41 };
    const juce::Colour green       { 0xff86d97c };
    const juce::Colour blue        { 0xff79b2e0 };
} // namespace col

namespace metrics
{
    // Design space. The editor keeps this aspect ratio and scales the whole
    // faceplate as one piece.
    constexpr float designWidth  = 900.0f;
    constexpr float designHeight = 400.0f;
    constexpr float margin       = 16.0f;
    constexpr float corner       = 5.0f;

    // Type sizes in design units. At 1x these are the pixels the user sees, so
    // no legend is allowed below 9.
    constexpr float legendSize   = 10.0f;
    constexpr float valueSize    = 15.0f;
    constexpr float footerSize   = 9.0f;
    constexpr float numberSize   = 30.0f;
} // namespace metrics
} // namespace eec::ui
