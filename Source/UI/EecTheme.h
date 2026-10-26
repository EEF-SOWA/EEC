#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

/** EEC console palette and metrics.

    The panel is a matte graphite faceplate with silk-screened legends, black
    plastic knobs and small LED tallies - the visual grammar of a large-format
    mixing console. The artwork is original: no commercial faceplate, logo or
    artwork is reproduced.
*/
namespace eec::ui::col
{
inline const juce::Colour desk       { 0xff0d0f12 };  // behind the faceplate
inline const juce::Colour panel      { 0xff17191d };  // faceplate
inline const juce::Colour panelHi    { 0xff22262c };  // raised control face
inline const juce::Colour groove     { 0xff0a0b0d };  // inset wells
inline const juce::Colour hair       { 0xff34393f };  // printed rules
inline const juce::Colour cream      { 0xffe9e3d3 };  // silk-screen ink
inline const juce::Colour creamDim   { 0xff9a9ea4 };
inline const juce::Colour creamFaint { 0xff5d6267 };
inline const juce::Colour red        { 0xffc8493a };
inline const juce::Colour amber      { 0xffe3a33f };
inline const juce::Colour green      { 0xff74c46c };
inline const juce::Colour blue       { 0xff6ea3cf };
} // namespace eec::ui::col

namespace eec::ui::metrics
{
inline constexpr float designWidth  = 820.0f;
inline constexpr float designHeight = 312.0f;
inline constexpr float margin      = 16.0f;
inline constexpr float headerHeight = 56.0f;
inline constexpr float footerHeight = 30.0f;
inline constexpr float corner       = 4.0f;
} // namespace eec::ui::metrics
