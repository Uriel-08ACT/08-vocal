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

/** A host transport at 120 BPM that the test moves by hand. */
struct FakeTransport final : juce::AudioPlayHead
{
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo info;
        info.setBpm (120.0);
        info.setTimeSignature (TimeSignature { 4, 4 });
        info.setPpqPosition (ppq);
        info.setIsPlaying (playing);
        return info;
    }

    void advance (int samples) { ppq += samples / 44100.0 * 2.0; }

    double ppq = 0.0;
    bool playing = false;
};

/** Presses at the middle of a component, moves up by `dragUp` pixels and lets go. */
static void press (juce::Component& c, float dragUp)
{
    const auto from = c.getLocalBounds().toFloat().getCentre();
    const auto to = from.translated (0.0f, -dragUp);
    const auto now = juce::Time::getCurrentTime();
    const auto event = [&] (juce::Point<float> at, bool dragged)
    {
        return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), at, juce::ModifierKeys::leftButtonModifier,
                                 0.5f, 0.0f, 0.0f, 0.0f, 0.0f, &c, &c, now, from, now, 1, dragged);
    };
    c.mouseDown (event (from, false));
    if (dragUp > 0.0f)
        c.mouseDrag (event (to, true));
    c.mouseUp (event (to, dragUp > 0.0f));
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
    FakeTransport transport;
    juce::AudioBuffer<float> block (2, 512);
    block.clear();

    if (shots != juce::File())
        screenshot (*editor, shots.getChildFile ("empty.png"));
    check (! plugin->loadSource (juce::File::getCurrentWorkingDirectory().getChildFile ("missing.wav")), "missing file is rejected");
    check (plugin->loadSource (temp.getFile()), "loads a wav");

    for (auto* child : editor->getChildren())
        if (auto* tile = dynamic_cast<EffectTile*> (child); tile != nullptr && tile->getName() == "PHONE")
        {
            const auto amount = [&] { return plugin->parameters.getRawParameterValue ("phone")->load(); };
            press (*tile, 0.0f);
            check (std::abs (amount() - 0.6f) < 0.01f, "clicking an effect switches it on");
            press (*tile, 15.0f);
            const auto dragged = amount();
            check (dragged > 0.65f && dragged < 1.0f, "dragging up adds more of it");
            press (*tile, 0.0f);
            check (amount() < 0.001f, "clicking again switches it off");
            press (*tile, 0.0f);
            check (std::abs (amount() - dragged) < 0.01f, "and back on at the same amount");
            press (*tile, 0.0f);
        }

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

        // Capture arms while stopped, records from beat 10 and ends when the host loops back.
        plugin->setPlayHead (&transport);
        plugin->startCapture();
        plugin->processBlock (block, midi);
        check (plugin->isWaitingForPlayback(), "capture waits for the host to play");
        transport.playing = true;
        transport.ppq = 10.0;
        for (int at = 0; at + 512 <= phrase.getNumSamples(); at += 512)
        {
            for (int ch = 0; ch < 2; ++ch)
                block.copyFrom (ch, 0, phrase, ch, at, 512);
            plugin->processBlock (block, midi);
            transport.advance (512);
        }
        transport.ppq = 4.0;
        plugin->processBlock (block, midi);

        wait (500, [&]
        {
            check (! plugin->isCapturing() && plugin->getSourceName().startsWith ("Capture"), "capture ends at the loop and becomes the source");
            created.push_back (Vocal08Processor::getFolder ("Captures").getChildFile (plugin->getSourceName() + ".wav"));
            check (restored->getRiser() != nullptr && std::abs (restored->getStartSeconds() - 1.5) < 1e-6
                       && restored->parameters.getRawParameterValue ("drive")->load() > 0.5f, "project state restores");

            // The phrase holds 48000 samples of silence, so the vocal enters 48000 samples after beat 10.
            const auto captured = plugin->getRiser();
            check (captured != nullptr && plugin->canAutoPlace() && plugin->getVocalBar() == 4, "knows where the vocal comes in");
            const auto expectedEnd = 10.0 / 2.0 * 44100.0 + 48000.0;
            const auto play = [&] (Vocal08Processor& p, double fromPpq)
            {
                p.setPlayHead (&transport);
                transport.ppq = fromPpq;
                std::vector<float> out;
                while (transport.ppq < 14.0)
                {
                    block.clear();
                    p.processBlock (block, midi);
                    out.insert (out.end(), block.getReadPointer (0), block.getReadPointer (0) + 512);
                    transport.advance (512);
                }
                return out;
            };
            const auto matches = [captured, expectedEnd] (const std::vector<float>& out, double fromPpq)
            {
                // Find the exact offset near the expected one, then require every sample to match.
                const auto nominal = (int) std::llround (expectedEnd - (double) captured->size() - fromPpq * 22050.0);
                for (int offset = nominal - 5; offset <= nominal + 20; ++offset)
                {
                    bool same = true;
                    for (int i = 0; same && i < (int) out.size(); ++i)
                    {
                        const auto inside = i >= offset && i < offset + (int) captured->size();
                        same = std::abs (out[(size_t) i] - (inside ? captured->left[(size_t) (i - offset)] : 0.0f)) < 1.0e-6f;
                    }
                    if (same)
                        return true;
                }
                return false;
            };
            check (matches (play (*plugin, 6.0), 6.0), "auto place plays the riser right up to the vocal");
            check (matches (play (*plugin, 11.013), 11.013), "auto place works when playback starts inside the riser");

            juce::MemoryBlock placedState;
            plugin->getStateInformation (placedState);
            restored->setStateInformation (placedState.getData(), (int) placedState.getSize());
            wait (400, [&, play, matches]
            {
                check (matches (play (*restored, 6.0), 6.0), "auto place survives saving and reopening");
                plugin->parameters.getParameter ("auto")->setValueNotifyingHost (0.0f);
                const auto silent = play (*plugin, 6.0);
                check (std::all_of (silent.begin(), silent.end(), [] (float x) { return std::abs (x) < 1.0e-9f; }), "auto place can be switched off");
                plugin->parameters.getParameter ("auto")->setValueNotifyingHost (1.0f);
                plugin->parameters.getParameter ("pitch")->setValueNotifyingHost (0.5f);
                plugin->parameters.getParameter ("filter")->setValueNotifyingHost (0.8f);
                plugin->parameters.getParameter ("chorus")->setValueNotifyingHost (0.35f);
                wait (1000, [&]
                {
                    if (shots != juce::File())
                        screenshot (*editor, shots.getChildFile ("captured.png"));
                    juce::MessageManager::getInstance()->stopDispatchLoop();
                });
            });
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
