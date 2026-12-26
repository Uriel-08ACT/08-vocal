#pragma once

#include <juce_audio_utils/juce_audio_utils.h>

#include "RiserEngine.h"

/** Every effect amount, in the order used by presets and render keys. */
constexpr std::array<const char*, 6> effectIds { "pitch", "filter", "phone", "chorus", "drive", "tremolo" };

/** Passes audio through untouched and can capture it. The rendered riser is played on top,
    either as a preview or automatically, right before the captured vocal comes in.
    All loading and rendering happens on the message thread. */
class Vocal08Processor final : public juce::AudioProcessor,
                               public juce::ChangeBroadcaster,
                               private juce::Timer
{
public:
    Vocal08Processor();
    ~Vocal08Processor() override;

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    using juce::AudioProcessor::processBlock;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // Message thread only.
    bool loadSource (const juce::File&, double startSeconds = 0.0);
    void setStartSeconds (double);
    double getStartSeconds() const { return startSeconds; }
    const riser::Stereo& getSource() const { return source; }
    double getSourceRate() const { return sourceRate; }
    juce::String getSourceName() const { return sourceFile.getFileNameWithoutExtension(); }
    std::shared_ptr<const riser::Stereo> getRiser() const { return riserAudio; }
    juce::File writeRiserFile();

    /** Arms capture. Recording runs while the host plays, and ends by itself when it stops or loops. */
    void startCapture();
    void stopCapture();
    bool isCapturing() const { return capturing.load(); }
    bool isWaitingForPlayback() const { return isCapturing() && captureLength.load() == 0; }
    double getCapturedSeconds() const { return captureLength.load() / rate.load(); }

    void setPreviewing (bool);
    bool isPreviewing() const { return previewing.load(); }
    double getPreviewPosition() const { return previewPosition.load(); }
    double getBpm() const { return bpm.load(); }

    /** Only captures know where they sit in the song, so only they can be placed automatically. */
    bool canAutoPlace() const { return placed.load(); }
    /** The bar, counted from one, in which the vocal comes in. */
    int getVocalBar() const { return (int) std::floor (vocalPpq.load() / beatsPerBar.load() + 1.0e-3) + 1; }

    static juce::File getFolder (const juce::String& name);

    juce::AudioProcessorValueTreeState parameters;
    std::atomic<bool> loop { false };

private:
    struct RenderKey
    {
        double rate = 0, bpm = 0, beats = 0, start = 0;
        int source = -1;
        bool instrument = false;
        std::array<float, effectIds.size()> amounts {};
        bool operator== (const RenderKey& o) const
        {
            return std::tie (rate, bpm, beats, start, source, instrument, amounts)
                == std::tie (o.rate, o.bpm, o.beats, o.start, o.source, o.instrument, o.amounts);
        }
    };

    /** Where a capture began on the host timeline, in quarter notes. */
    struct Anchor
    {
        bool valid = false;
        double ppq = 0.0, bpm = 120.0;
    };

    struct Transport
    {
        bool known = false, playing = false;
        double ppq = 0.0;
    };

    void timerCallback() override;
    bool loadSource (const juce::File&, double start, Anchor);
    void renderRiser (const RenderKey&);
    void publishRiser (std::shared_ptr<const riser::Stereo>);
    Transport readTransport();
    void recordCapture (const juce::AudioBuffer<float>&, const Transport&);
    void playPreview (juce::AudioBuffer<float>&);
    void playInPlace (juce::AudioBuffer<float>&, const Transport&);
    RenderKey currentKey() const;
    bool isOn (const char* id) const { return parameters.getRawParameterValue (id)->load() > 0.5f; }

    riser::Stereo source;
    double sourceRate = 44100.0, startSeconds = 0.0;
    int sourceVersion = 0;
    RenderKey rendered;

    juce::CriticalSection sourceLock; // guards sourceFile and pending*, which state calls may touch
    juce::File sourceFile, pendingFile;
    double pendingStart = 0.0, savedStart = 0.0;
    Anchor anchor, pendingAnchor;
    bool hasPending = false;

    juce::SpinLock riserLock;
    std::shared_ptr<const riser::Stereo> riserAudio;

    juce::SpinLock captureLock;
    juce::AudioBuffer<float> captureBuffer;

    std::atomic<double> rate { 44100.0 }, bpm { 120.0 }, beatsPerBar { 4.0 }, previewPosition { 0.0 };
    std::atomic<int> captureLength { 0 };
    std::atomic<bool> capturing { false }, previewing { false }, rewind { false };
    std::atomic<bool> captureFinished { false }, placed { false };
    std::atomic<double> vocalPpq { 0.0 }, capturePpq { 0.0 }, captureBpm { 120.0 };
    std::atomic<bool> captureAnchored { false };

    // Audio thread only.
    int playIndex = 0;
    double expectedPpq = 0.0;
    juce::int64 placeIndex = 0;
    bool placing = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Vocal08Processor)
};
