// SPDX-License-Identifier: AGPL-3.0-or-later
// Renders the editor to PNG files (headless) so the UI can be inspected: render_ui <outdir> [scale]
#include "../Source/Plugin/PluginProcessor.h"
#include "../Source/Plugin/Theme.h"
#include <random>

using namespace sunmaster;

static std::vector<float> music (int n, unsigned seed, bool bright)
{
    // pink-ish noise with a few tonal components; "bright" = reference, otherwise a duller / boomier project
    std::mt19937 rng (seed);
    std::normal_distribution<float> nd (0.f, 0.12f);
    std::vector<float> x ((size_t) n);
    float b0 = 0, b1 = 0, b2 = 0, hp = 0, lpf = 0, soft = 0;
    for (int i = 0; i < n; ++i)
    {
        const float w = nd (rng);
        b0 = 0.99765f * b0 + w * 0.0990460f; b1 = 0.96300f * b1 + w * 0.2965164f; b2 = 0.57000f * b2 + w * 1.0526913f;
        float pink = (b0 + b1 + b2 + w * 0.1848f) * 0.5f;
        lpf += 0.02f * (w - lpf);
        hp = w - lpf;
        const float t = (float) i / 44100.f;
        const float tone = 0.05f * std::sin (6.2831853f * 110.f * t) + 0.03f * std::sin (6.2831853f * 440.f * t) + 0.015f * std::sin (6.2831853f * 2200.f * t);
        const float raw = bright ? pink * 0.7f + hp * 0.5f : pink * 1.1f + lpf * 1.6f;
        soft += 0.3f * (raw - soft); // extra roll-off so the slope resembles real music (~-4.5 dB/oct)
        x[(size_t) i] = soft * 2.0f + tone;
    }
    return x;
}

static void feed (SunMasterProcessor& p, const std::vector<float>& in, size_t from, size_t count)
{
    juce::MidiBuffer midi;
    for (size_t pos = from; pos < from + count && pos + 512 <= in.size(); pos += 512)
    {
        juce::AudioBuffer<float> b (2, 512);
        for (int c = 0; c < 2; ++c) b.copyFrom (c, 0, in.data() + pos, 512);
        p.processBlock (b, midi);
    }
}

static float gScale = 1.0f;

static void save (juce::Component& c, const juce::File& f)
{
    auto img = c.createComponentSnapshot (c.getLocalBounds(), true, gScale);
    f.deleteFile();
    juce::FileOutputStream out (f);
    juce::PNGImageFormat().writeImageToStream (img, out);
    std::printf ("wrote %s\n", f.getFullPathName().toRawUTF8());
}

static void pump (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); }

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    juce::File outDir (argc > 1 ? argv[1] : ".");
    if (argc > 2) gScale = (float) std::atof (argv[2]); // e.g. 2 for retina screenshots
    const double sr = 44100;

    {
        // the logo, for icon files: 1024 px, transparent corners
        juce::Image logo (juce::Image::ARGB, 1024, 1024, true);
        juce::Graphics lg (logo);
        theme::drawLogo (lg, logo.getBounds().toFloat());
        auto f = outDir.getChildFile ("logo_1024.png");
        f.deleteFile();
        juce::FileOutputStream out (f);
        juce::PNGImageFormat().writeImageToStream (logo, out);
    }

    SunMasterProcessor p;
    p.prepareToPlay (sr, 512);
    std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
    ed->setSize (1040, 790);
    pump (200);
    save (*ed, outDir.getChildFile ("ui_1_empty.png"));

    // reference file
    const auto ref = music ((int) sr * 6, 5, true);
    auto file = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("Reference master.wav");
    file.deleteFile();
    {
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (file), sr, 1, 24, {}, 0));
        juce::AudioBuffer<float> b (1, (int) ref.size());
        b.copyFrom (0, 0, ref.data(), (int) ref.size());
        w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
    }
    p.loadReferenceFile (file);
    pump (1500);
    save (*ed, outDir.getChildFile ("ui_2_reference_only.png"));

    // learn the project, then keep playing so the live analyser is active
    const auto proj = music ((int) sr * 8, 9, false);
    p.apvts.getParameter ("learn")->setValueNotifyingHost (1.0f);
    for (int s = 0; s < 26; ++s) { feed (p, proj, (size_t) (s % 6) * (size_t) sr, (size_t) sr); pump (40); } // ~25 s of music
    pump (800);
    p.apvts.getParameter ("learn")->setValueNotifyingHost (0.0f);
    pump (1500);
    for (int s = 0; s < 6; ++s) { feed (p, proj, (size_t) s * 20000, 20000); pump (60); }
    save (*ed, outDir.getChildFile ("ui_3_matched.png"));

    p.setManualBands ({ { 3500.0f, 3.0f, 0.8f }, { 110.0f, -2.5f, 1.3f }, { 9000.0f, -3.0f, 0.6f } });
    pump (900);
    for (int s = 0; s < 4; ++s) { feed (p, proj, (size_t) s * 20000, 20000); pump (60); }
    save (*ed, outDir.getChildFile ("ui_5_manual_bands.png"));
    p.setManualBands ({});
    pump (600);

    ed->setSize (860, 690);
    pump (200);
    for (int s = 0; s < 3; ++s) { feed (p, proj, (size_t) s * 20000, 20000); pump (60); }
    save (*ed, outDir.getChildFile ("ui_4_small.png"));
    file.deleteFile();
    return 0;
}
