// Drives the real processor and editor: load, render, preview, capture, export, state.
// Usage: plugin_tests [folder for editor screenshots]

#include "../src/PluginEditor.h"

#include <iostream>

static int failures = 0;
static void check (bool ok, const char* what)
{
    std::cout << (ok ? "ok    " : "FAIL  ") << what << std::endl;
    failures += ok ? 0 : 1;
}

static void wait (int ms, std::function<void()> next) { juce::Timer::callAfterDelay (ms, std::move (next)); }

static juce::AudioBuffer<float> makePhrase (double rate)
{
    juce::AudioBuffer<float> b (2, (int) (rate * 3.0));
    b.clear();
    for (int i = (int) rate; i < b.getNumSamples(); ++i)
    {
        const auto t = i / rate - 1.0;
        const auto syllable = std::pow (std::abs (std::sin (t * 7.0)), 0.7);
        float x = 0.0f;
        for (int h = 1; h < 14; ++h)
            x += (float) (std::sin (juce::MathConstants<double>::twoPi * 170.0 * h * t) / h * 0.25 * syllable);
        b.setSample (0, i, x);
        b.setSample (1, i, x);
    }
    return b;
}

static void screenshot (juce::Component& c, const juce::File& file)
{
    file.deleteFile();
    juce::FileOutputStream out (file);
    juce::PNGImageFormat().writeImageToStream (c.createComponentSnapshot (c.getLocalBounds(), true, 2.0f), out);
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    const auto shots = argc > 1 ? juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]) : juce::File();
    const juce::TemporaryFile temp (".wav");
    std::vector<juce::File> created;

    // 48 kHz source in a 44.1 kHz session, so the resampling path is covered.
    const auto phrase = makePhrase (48000.0);
    {
        std::unique_ptr<juce::OutputStream> stream = temp.getFile().createOutputStream();
        auto writer = juce::WavAudioFormat().createWriterFor (stream, juce::AudioFormatWriterOptions {}
            .withSampleRate (48000.0).withNumChannels (2).withBitsPerSample (24));
        writer->writeFromAudioSampleBuffer (phrase, 0, phrase.getNumSamples());
    }

    auto plugin = std::make_unique<Vocal08Processor>();
    auto restored = std::make_unique<Vocal08Processor>();
    plugin->setPlayConfigDetails (2, 2, 44100.0, 512);
    plugin->prepareToPlay (44100.0, 512);
    std::unique_ptr<juce::AudioProcessorEditor> editor (plugin->createEditor());
    juce::MidiBuffer midi;
    juce::AudioBuffer<float> block (2, 512);
    block.clear();

    if (shots != juce::File())
        screenshot (*editor, shots.getChildFile ("empty.png"));
    check (! plugin->loadSource (juce::File::getCurrentWorkingDirectory().getChildFile ("missing.wav")), "missing file is rejected");
    check (plugin->loadSource (temp.getFile()), "loads a wav");
    plugin->parameters.getParameter ("drive")->setValueNotifyingHost (1.0f);

    wait (400, [&]
    {
        const auto riser = plugin->getRiser();
        check (riser != nullptr && riser->size() == 44100, "default riser is half a bar at 120 BPM");
        const auto file = plugin->writeRiserFile();
        created.push_back (file);
        juce::AudioFormatManager formats;
        formats.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
        check (reader != nullptr && reader->lengthInSamples == 44100 && juce::approximatelyEqual (reader->sampleRate, 44100.0), "exports a matching wav");
        const auto second = plugin->writeRiserFile();
        created.push_back (second);
        check (second != file, "exports never overwrite each other");

        plugin->setPreviewing (true);
        for (int i = 0; i < 60; ++i)
            plugin->processBlock (block, midi);
        wait (900, [&] {
        if (shots != juce::File())
            screenshot (*editor, shots.getChildFile ("playing.png"));
        plugin->setPreviewing (true);
        float peak = 0.0f;
        int blocks = 0;
        for (; plugin->isPreviewing() && blocks < 200; ++blocks)
        {
            block.clear();
            plugin->processBlock (block, midi);
            peak = juce::jmax (peak, block.getMagnitude (0, 512));
        }
        check (peak > 0.5f && blocks == 87, "preview plays once and stops");

        block.setSample (0, 5, 0.25f);
        block.setSample (0, 6, 0.0f);
        plugin->processBlock (block, midi);
        check (juce::exactlyEqual (block.getSample (0, 5), 0.25f), "audio passes through untouched");

        juce::MemoryBlock state;
        plugin->setStartSeconds (1.5);
        plugin->getStateInformation (state);
        restored->prepareToPlay (44100.0, 512);
        restored->setStateInformation (state.getData(), (int) state.getSize());

        plugin->startCapture();
        for (int at = 0; at + 512 <= phrase.getNumSamples(); at += 512)
        {
            for (int ch = 0; ch < 2; ++ch)
                block.copyFrom (ch, 0, phrase, ch, at, 512);
            plugin->processBlock (block, midi);
        }
        plugin->stopCapture();
        check (plugin->getSourceName().startsWith ("Capture"), "capture becomes the source");
        created.push_back (Vocal08Processor::getFolder ("Captures").getChildFile (plugin->getSourceName() + ".wav"));

        wait (400, [&]
        {
            check (plugin->getRiser() != nullptr, "capture renders a riser");
            check (restored->getRiser() != nullptr && std::abs (restored->getStartSeconds() - 1.5) < 1e-6
                       && restored->parameters.getRawParameterValue ("drive")->load() > 0.5f, "project state restores");
            if (shots != juce::File())
                screenshot (*editor, shots.getChildFile ("captured.png"));
            juce::MessageManager::getInstance()->stopDispatchLoop();
        });
        });
    });

    juce::MessageManager::getInstance()->runDispatchLoop();
    editor.reset();
    plugin.reset();
    restored.reset();
    for (const auto& f : created)
        f.deleteFile();
    std::cout << failures << " failures" << std::endl;
    return failures == 0 ? 0 : 1;
}
