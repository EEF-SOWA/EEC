/*
    Offscreen faceplate renderer.

    The editor normally lives inside a DAW, where nobody can diff two builds of
    the panel. This tiny console app instantiates the real processor and the
    real editor, paints them into an image at 2x, writes a PNG and prints a
    per-region ink audit, so a reviewer can look at the panel and a CI run can
    at least prove every printed block is actually there.
*/

#include <cmath>
#include <cstdio>

#include <juce_audio_utils/juce_audio_utils.h>

#include "Plugin/Editor.h"
#include "UI/EecTheme.h"
#include "Plugin/Processor.h"

namespace
{
struct Region
{
    const char* name;
    float x, y, w, h;
};

// Design-space rectangles, one per printed area of the faceplate.
const Region kRegions[] =
{
    { "wordmark",       28.0f,   4.0f, 250.0f,  50.0f },
    { "subtitle",       28.0f,  48.0f, 460.0f,  20.0f },
    { "header-right",  486.0f,   6.0f, 404.0f,  88.0f },
    { "header-rule",    28.0f,  94.0f, 844.0f,   7.0f },
    { "character-bank", 28.0f, 112.0f, 182.0f, 252.0f },
    { "knob-drive",    218.0f,  96.0f, 178.0f, 220.0f },
    { "knob-interaction", 400.0f, 96.0f, 178.0f, 220.0f },
    { "knob-output",   582.0f,  96.0f, 178.0f, 220.0f },
    { "values-row",    220.0f, 286.0f, 540.0f,  28.0f },
    { "status-band",   220.0f, 316.0f, 570.0f,  52.0f },
    { "output-meter",  802.0f, 100.0f,  50.0f, 260.0f },
    { "footer",         28.0f, 372.0f, 844.0f,  20.0f },
};

int render (const juce::String& path, int width, int height, int scale)
{
    EecProcessor processor;
    processor.prepareToPlay (48000.0, 512);

    // Push a little signal first, so the peak meter in the render sits at a
    // realistic level instead of showing a silent strip.
    {
        juce::AudioBuffer<float> buffer (2, 512);
        for (int block = 0; block < 4; ++block)
        {
            for (int i = 0; i < 512; ++i)
            {
                const float v = 0.35f * std::sin (juce::MathConstants<float>::twoPi * 220.0f
                                                  * (float) (block * 512 + i) / 48000.0f);
                buffer.setSample (0, i, v);
                buffer.setSample (1, i, v);
            }
            juce::MidiBuffer midi;
            processor.processBlock (buffer, midi);
        }
    }

    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
    if (editor == nullptr)
    {
        std::fprintf (stderr, "EEC preview: processor returned no editor\n");
        return 1;
    }

    // The resize grip is a host affordance, not part of the faceplate.
    editor->setResizable (false, false);
    editor->setSize (width, height);

    juce::Image image (juce::Image::ARGB, width * scale, height * scale, true);
    {
        juce::Graphics g (image);
        g.addTransform (juce::AffineTransform::scale ((float) scale));
        editor->paintEntireComponent (g, true);
    }

    const juce::File file (juce::File::getCurrentWorkingDirectory().getChildFile (path));
    file.deleteFile();
    if (auto stream = file.createOutputStream())
    {
        juce::PNGImageFormat png;
        if (! png.writeImageToStream (image, *stream))
        {
            std::fprintf (stderr, "EEC preview: PNG encode failed\n");
            return 1;
        }
    }
    else
    {
        std::fprintf (stderr, "EEC preview: cannot write %s\n", file.getFullPathName().toRawUTF8());
        return 1;
    }

    const juce::Image::BitmapData data (image, juce::Image::BitmapData::readOnly);
    const juce::Colour desk (0xff0d0f12);
    const double total = (double) image.getWidth() * (double) image.getHeight();

    juce::int64 painted = 0, bright = 0;
    double lumaSum = 0.0;
    for (int y = 0; y < image.getHeight(); ++y)
        for (int x = 0; x < image.getWidth(); ++x)
        {
            const auto c = data.getPixelColour (x, y);
            const double luma = 0.2126 * c.getFloatRed() + 0.7152 * c.getFloatGreen()
                              + 0.0722 * c.getFloatBlue();
            lumaSum += luma;
            if (c.getARGB() != desk.getARGB() && luma > 0.02)
                ++painted;
            if (luma > 0.55)
                ++bright;
        }

    std::printf ("EEC preview: %s\n", file.getFullPathName().toRawUTF8());
    std::printf ("  frame      %d x %d (design %d x %d, scale %d)\n",
                 image.getWidth(), image.getHeight(), width, height, scale);
    std::printf ("  painted    %.1f %% of frame, bright %.2f %%, mean luma %.3f\n",
                 100.0 * (double) painted / total, 100.0 * (double) bright / total, lumaSum / total);
    std::printf ("  channel    %d (linked: %d, latency %d smp)\n",
                 processor.getResolvedChannel(), processor.getLiveChannelCount(),
                 processor.getLatencySamples());

    bool ok = painted > (juce::int64) (total * 0.25) && bright > 500;
    std::printf ("  region print-ink:");
    for (const auto& r : kRegions)
    {
        const int x0 = juce::jlimit (0, image.getWidth() - 1, (int) std::lround (r.x * (float) scale));
        const int y0 = juce::jlimit (0, image.getHeight() - 1, (int) std::lround (r.y * (float) scale));
        const int x1 = juce::jlimit (0, image.getWidth(), (int) std::lround ((r.x + r.w) * (float) scale));
        const int y1 = juce::jlimit (0, image.getHeight(), (int) std::lround ((r.y + r.h) * (float) scale));

        juce::int64 ink = 0, area = 0;
        for (int y = y0; y < y1; ++y)
            for (int x = x0; x < x1; ++x)
            {
                ++area;
                const auto c = data.getPixelColour (x, y);
                const double luma = 0.2126 * c.getFloatRed() + 0.7152 * c.getFloatGreen()
                                  + 0.0722 * c.getFloatBlue();
                if (luma > 0.30)
                    ++ink;
            }

        const double pct = area > 0 ? 100.0 * (double) ink / (double) area : 0.0;
        std::printf (" %s %.0f%%", r.name, pct);
        if (pct < 1.0)
        {
            std::fprintf (stderr, "\nEEC preview: region '%s' printed nothing\n", r.name);
            ok = false;
        }
    }
    std::printf ("\n");

    // Coarse ASCII dump: enough to see block structure without an image viewer.
    const int cols = 100;
    const int rows = 34;
    std::printf ("  ascii (%d x %d):\n", cols, rows);
    for (int ry = 0; ry < rows; ++ry)
    {
        juce::String line;
        for (int rx = 0; rx < cols; ++rx)
        {
            const int x0 = (rx * image.getWidth()) / cols;
            const int x1 = ((rx + 1) * image.getWidth()) / cols;
            const int y0 = (ry * image.getHeight()) / rows;
            const int y1 = ((ry + 1) * image.getHeight()) / rows;

            double sum = 0.0;
            int n = 0;
            for (int y = y0; y < y1; y += 2)
                for (int x = x0; x < x1; x += 2)
                {
                    const auto c = data.getPixelColour (x, y);
                    sum += 0.2126 * c.getFloatRed() + 0.7152 * c.getFloatGreen() + 0.0722 * c.getFloatBlue();
                    ++n;
                }

            const double luma = n > 0 ? sum / (double) n : 0.0;
            const char* ramp = " .:-=+*#%@";
            const int idx = juce::jlimit (0, 9, (int) std::lround (luma * 12.0));
            line << ramp[idx] << ramp[idx];
        }
        std::printf ("  |%s|\n", line.toRawUTF8());
    }

    return ok ? 0 : 1;
}
} // namespace

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;

    const juce::String path = argc > 1 ? juce::String::fromUTF8 (argv[1]) : juce::String ("eec-ui-preview.png");
    const int width = argc > 2 ? juce::String::fromUTF8 (argv[2]).getIntValue()
                               : (int) eec::ui::metrics::designWidth;
    const int height = argc > 3 ? juce::String::fromUTF8 (argv[3]).getIntValue()
                                : (int) eec::ui::metrics::designHeight;

    return render (path, juce::jmax (320, width), juce::jmax (200, height), 2);
}