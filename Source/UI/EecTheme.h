#pragma once

#include <juce_graphics/juce_graphics.h>

namespace eec::ui
{
// Console palette: matte graphite plate, cream silkscreen, one accent (amber).
// Green only ever means "linked / safe level" and red only ever means "clip".
namespace col
{
    const juce::Colour desk        { 0xff0c0e11 };
    const juce::Colour panel       { 0xff191c21 };
    const juce::Colour panelHi     { 0xff252a31 };
    const juce::Colour groove      { 0xff090a0c };
    const juce::Colour hair        { 0xff3a4048 };
    const juce::Colour cream       { 0xfff2ecd9 };
    const juce::Colour creamDim    { 0xffb4b9c0 };
    const juce::Colour red         { 0xffd0503c };
    const juce::Colour amber       { 0xfff0ac41 };
    const juce::Colour green       { 0xff86d97c };
} // namespace col

namespace metrics
{
    // Design space. The editor keeps this aspect ratio and scales the whole
    // faceplate as one piece.
    constexpr float designWidth  = 900.0f;
    constexpr float designHeight = 400.0f;
    constexpr float corner       = 4.0f;

    // Below this scale the legends would drop under 10.5 px.
    constexpr float minScale     = 0.88f;
    constexpr float maxScale     = 1.5f;

    // Type sizes in design units; at 1x these are the pixels the user sees.
    constexpr float legendSize   = 12.0f;
    constexpr float valueSize    = 20.0f;
    constexpr float numberSize   = 28.0f;
    constexpr float wordmarkSize = 40.0f;
} // namespace metrics
} // namespace eec::ui
