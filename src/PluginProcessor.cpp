#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
constexpr double maxSourceSeconds = 600.0;
constexpr double maxCaptureSeconds = 30.0;

juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "length", 1 }, "Length",
                    juce::StringArray { "1/4 BAR", "1/2 BAR", "1 BAR", "2 BARS", "4 BARS" }, 1));
    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "mode", 1 }, "Mode",
                    juce::StringArray { "VOX", "INST" }, 0));
    for (const auto* id : effectIds)
        layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id, 1 },
                        juce::String (id).substring (0, 1).toUpperCase() + juce::String (id).substring (1),
                        juce::NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.0f));
    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "auto", 1 }, "Auto Place", false));
    return layout;
}

riser::Stereo toStereo (const juce::AudioBuffer<float>& buffer, int numSamples)
{
    riser::Stereo s;
    const auto* l = buffer.getReadPointer (0);
    const auto* r = buffer.getReadPointer (juce::jmin (1, buffer.getNumChannels() - 1));
    s.left.assign (l, l + numSamples);
    s.right.assign (r, r + numSamples);
    return s;
}

std::vector<float> resample (const float* input, int numInput, double ratio)
{
    // Pad the end: the interpolator reads ahead of its nominal position.
    std::vector<float> padded (input, input + numInput);
    padded.resize ((size_t) numInput + 512, 0.0f);
    const auto latency = (int) (juce::WindowedSincInterpolator::getBaseLatency() / ratio);
    const auto numOutput = (int) (numInput / ratio);
    std::vector<float> out ((size_t) (numOutput + latency));
    juce::WindowedSincInterpolator interpolator;
    interpolator.process (ratio, padded.data(), out.data(), (int) out.size(), (int) padded.size(), 0);
    out.erase (out.begin(), out.begin() + latency);
    return out;
}

bool writeWav (const juce::File& file, const riser::Stereo& audio, double sampleRate)
{
    file.deleteFile();
    std::unique_ptr<juce::OutputStream> stream = file.createOutputStream();
    if (stream == nullptr)
        return false;

    juce::WavAudioFormat format;
    auto writer = format.createWriterFor (stream, juce::AudioFormatWriterOptions {}
                                                      .withSampleRate (sampleRate)
                                                      .withNumChannels (2)
                                                      .withBitsPerSample (24));
    if (writer == nullptr)
        return false;

    const float* channels[] { audio.left.data(), audio.right.data() };
    return writer->writeFromFloatArrays (channels, 2, (int) audio.size());
}
}

Vocal08Processor::Vocal08Processor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "Vocal08", createLayout())
{
    startTimerHz (15);
}

Vocal08Processor::~Vocal08Processor() { stopTimer(); }

juce::File Vocal08Processor::getFolder (const juce::String& name)
{
    auto folder = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                      .getChildFile ("08 Vocal").getChildFile (name);
    folder.createDirectory();
    return folder;
}

//==============================================================================
void Vocal08Processor::prepareToPlay (double sampleRate, int)
{
    const juce::SpinLock::ScopedLockType lock (captureLock);
    if (! juce::approximatelyEqual (sampleRate, rate.load()) || captureBuffer.getNumSamples() == 0)
    {
        capturing = false;
        captureLength = 0;
        captureBuffer.setSize (2, (int) (sampleRate * maxCaptureSeconds));
        rate = sampleRate;
    }
}

bool Vocal08Processor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    return (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo())
        && layouts.getMainInputChannelSet() == out;
}

void Vocal08Processor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const auto numChannels = buffer.getNumChannels();
    if (numChannels == 0)
        return;

    const auto transport = readTransport();
    if (capturing)
        recordCapture (buffer, transport);
    else if (previewing)
        playPreview (buffer);
    else if (transport.playing && placed && isOn ("auto"))
        playInPlace (buffer, transport);
    else
        placing = false;
}

Vocal08Processor::Transport Vocal08Processor::readTransport()
{
    Transport transport;
    if (auto* head = getPlayHead())
        if (const auto position = head->getPosition())
        {
            if (const auto hostBpm = position->getBpm(); hostBpm && *hostBpm >= 20.0)
                bpm = *hostBpm;
            if (const auto sig = position->getTimeSignature(); sig && sig->numerator > 0 && sig->denominator > 0)
                beatsPerBar = 4.0 * sig->numerator / sig->denominator;
            if (const auto ppq = position->getPpqPosition())
            {
                transport.known = true;
                transport.playing = position->getIsPlaying();
                transport.ppq = *ppq;
            }
        }
    return transport;
}

void Vocal08Processor::recordCapture (const juce::AudioBuffer<float>& buffer, const Transport& transport)
{
    const juce::SpinLock::ScopedTryLockType lock (captureLock);
    if (! lock.isLocked() || captureFinished)
        return;

    const auto at = captureLength.load();
    if (transport.known)
    {
        const auto stopped = ! transport.playing;
        const auto jumped = at > 0 && std::abs (transport.ppq - expectedPpq) > 0.1;
        if (at > 0 && (stopped || jumped))
            captureFinished = true;
        if (stopped || captureFinished)
            return;

        if (at == 0)
        {
            capturePpq = transport.ppq;
            captureBpm = bpm.load();
            captureAnchored = true;
        }
        expectedPpq = transport.ppq + buffer.getNumSamples() / rate.load() * bpm.load() / 60.0;
    }

    const auto count = juce::jmin (buffer.getNumSamples(), captureBuffer.getNumSamples() - at);
    for (int ch = 0; ch < 2; ++ch)
        captureBuffer.copyFrom (ch, at, buffer, juce::jmin (ch, buffer.getNumChannels() - 1), 0, count);
    captureLength = at + count;
    if (at + count >= captureBuffer.getNumSamples())
        captureFinished = true;
}

static void addRiserSample (juce::AudioBuffer<float>& buffer, int at, const riser::Stereo& riser, size_t index)
{
    if (buffer.getNumChannels() == 1)
        buffer.addSample (0, at, 0.5f * (riser.left[index] + riser.right[index]));
    else
    {
        buffer.addSample (0, at, riser.left[index]);
        buffer.addSample (1, at, riser.right[index]);
    }
}

void Vocal08Processor::playPreview (juce::AudioBuffer<float>& buffer)
{
    const juce::SpinLock::ScopedTryLockType lock (riserLock);
    if (! lock.isLocked() || riserAudio == nullptr)
        return;

    const auto length = (int) riserAudio->size();
    if (rewind.exchange (false) || playIndex >= length)
        playIndex = 0;

    for (int i = 0; i < buffer.getNumSamples(); ++i)
    {
        addRiserSample (buffer, i, *riserAudio, (size_t) playIndex);
        if (++playIndex >= length)
        {
            playIndex = 0;
            if (! loop)
            {
                previewing = false;
                break;
            }
        }
    }
    previewPosition = (double) playIndex / length;
}

void Vocal08Processor::playInPlace (juce::AudioBuffer<float>& buffer, const Transport& transport)
{
    const juce::SpinLock::ScopedTryLockType lock (riserLock);
    if (! lock.isLocked() || riserAudio == nullptr)
        return;

    // The riser's last sample lands on the vocal's first. Within a steady run the index just counts
    // on, so rounding of the host position cannot cause clicks; a jump or tempo change resyncs it.
    const auto length = (juce::int64) riserAudio->size();
    const auto samplesToVocal = (vocalPpq - transport.ppq) * 60.0 / bpm * rate;
    const auto wanted = length - (juce::int64) std::llround (samplesToVocal);
    if (! placing || std::abs (wanted - placeIndex) > 32)
        placeIndex = wanted;
    placing = true;

    for (int i = 0; i < buffer.getNumSamples(); ++i, ++placeIndex)
        if (placeIndex >= 0 && placeIndex < length)
            addRiserSample (buffer, i, *riserAudio, (size_t) placeIndex);
}

//==============================================================================
bool Vocal08Processor::loadSource (const juce::File& file, double start) { return loadSource (file, start, {}); }

bool Vocal08Processor::loadSource (const juce::File& file, double start, Anchor newAnchor)
{
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
    if (reader == nullptr || reader->lengthInSamples <= 0 || reader->sampleRate <= 0 || reader->numChannels == 0)
        return false;

    const auto length = (int) juce::jmin ((double) reader->lengthInSamples, maxSourceSeconds * reader->sampleRate);
    juce::AudioBuffer<float> buffer (juce::jmin (2, (int) reader->numChannels), length);
    if (! reader->read (&buffer, 0, length, 0, true, true))
        return false;

    source = toStereo (buffer, length);
    sourceRate = reader->sampleRate;
    ++sourceVersion;
    {
        const juce::ScopedLock lock (sourceLock);
        sourceFile = file;
        anchor = newAnchor;
    }
    setStartSeconds (start);
    return true;
}

void Vocal08Processor::setStartSeconds (double seconds)
{
    startSeconds = juce::jlimit (0.0, (double) source.size() / sourceRate, seconds);
    const juce::ScopedLock lock (sourceLock);
    savedStart = startSeconds;
}

void Vocal08Processor::startCapture()
{
    {
        const juce::SpinLock::ScopedLockType lock (captureLock);
        captureLength = 0;
        captureFinished = false;
        captureAnchored = false;
    }
    setPreviewing (false);
    capturing = true;
}

void Vocal08Processor::stopCapture()
{
    capturing = false;
    riser::Stereo captured;
    {
        const juce::SpinLock::ScopedLockType lock (captureLock);
        if (captureLength > 0)
            captured = toStereo (captureBuffer, captureLength);
    }

    if (captured.peak() < 0.001f)
        return;

    const auto file = getFolder ("Captures").getNonexistentChildFile (
        "Capture " + juce::Time::getCurrentTime().formatted ("%Y-%m-%d %H.%M.%S"), ".wav", false);
    if (! writeWav (file, captured, rate) || ! loadSource (file, 0.0, { captureAnchored, capturePpq, captureBpm }))
        return;

    if (captureAnchored)
        parameters.getParameter ("auto")->setValueNotifyingHost (1.0f);
}

void Vocal08Processor::setPreviewing (bool shouldPlay)
{
    rewind = true;
    previewPosition = 0.0;
    previewing = shouldPlay && riserAudio != nullptr;
}

//==============================================================================
Vocal08Processor::RenderKey Vocal08Processor::currentKey() const
{
    RenderKey key;
    key.rate = rate;
    key.bpm = bpm;
    const auto choice = juce::roundToInt (parameters.getRawParameterValue ("length")->load());
    key.beats = beatsPerBar * std::pow (2.0, choice - 2);
    key.start = startSeconds;
    key.source = sourceVersion;
    key.instrument = isOn ("mode");
    for (size_t i = 0; i < effectIds.size(); ++i)
        key.amounts[i] = parameters.getRawParameterValue (effectIds[i])->load();
    return key;
}

void Vocal08Processor::timerCallback()
{
    juce::File toLoad;
    double toStart = 0.0;
    Anchor toAnchor;
    {
        const juce::ScopedLock lock (sourceLock);
        if (std::exchange (hasPending, false))
        {
            toLoad = pendingFile;
            toStart = pendingStart;
            toAnchor = pendingAnchor;
        }
    }
    if (toLoad != juce::File())
        loadSource (toLoad, toStart, toAnchor);

    if (isCapturing() && captureFinished)
        stopCapture();

    if (const auto key = currentKey(); ! source.empty() && ! (key == rendered))
        renderRiser (key);
}

void Vocal08Processor::renderRiser (const RenderKey& key)
{
    rendered = key;

    riser::Settings s;
    s.sampleRate = key.rate;
    s.bpm = key.bpm;
    s.beats = key.beats;
    s.instrument = key.instrument;
    std::tie (s.pitch, s.filter, s.phone, s.chorus, s.drive, s.tremolo) = std::tuple_cat (key.amounts);

    // The engine only uses the first moments of the phrase, so convert just that part.
    const auto onset = riser::findOnset (source, (size_t) (key.start * sourceRate));
    const auto count = juce::jmin (source.size() - onset, (size_t) (2.0 * sourceRate));
    riser::Stereo phrase;
    if (count > 0)
    {
        const auto ratio = sourceRate / key.rate;
        if (juce::approximatelyEqual (ratio, 1.0))
        {
            phrase.left.assign (source.left.data() + onset, source.left.data() + onset + count);
            phrase.right.assign (source.right.data() + onset, source.right.data() + onset + count);
        }
        else
        {
            phrase.left = resample (source.left.data() + onset, (int) count, ratio);
            phrase.right = resample (source.right.data() + onset, (int) count, ratio);
        }
    }

    if (anchor.valid && count > 0)
        vocalPpq = anchor.ppq + (double) onset / sourceRate * anchor.bpm / 60.0;
    placed = anchor.valid && count > 0;

    auto result = riser::render (phrase, 0, s);
    publishRiser (result.empty() ? nullptr : std::make_shared<const riser::Stereo> (std::move (result)));
    sendChangeMessage();
}

void Vocal08Processor::publishRiser (std::shared_ptr<const riser::Stereo> next)
{
    {
        const juce::SpinLock::ScopedLockType lock (riserLock);
        riserAudio.swap (next);
    }
    // The previous riser is freed here, never on the audio thread.
}

juce::File Vocal08Processor::writeRiserFile()
{
    if (riserAudio == nullptr)
        return {};

    // The DAW project will reference this file, so it lives in Documents and is never reused.
    const auto name = juce::File::createLegalFileName ("Riser " + getSourceName().substring (0, 40) + " "
                                                       + juce::String (rendered.bpm, 0) + "bpm");
    const auto file = getFolder ("Risers").getNonexistentChildFile (name, ".wav", true);
    return writeWav (file, *riserAudio, rendered.rate) ? file : juce::File();
}

//==============================================================================
void Vocal08Processor::getStateInformation (juce::MemoryBlock& data)
{
    auto state = parameters.copyState();
    {
        const juce::ScopedLock lock (sourceLock);
        state.setProperty ("source", (hasPending ? pendingFile : sourceFile).getFullPathName(), nullptr);
        state.setProperty ("start", hasPending ? pendingStart : savedStart, nullptr);
        const auto& a = hasPending ? pendingAnchor : anchor;
        state.setProperty ("anchored", a.valid, nullptr);
        state.setProperty ("anchorPpq", a.ppq, nullptr);
        state.setProperty ("anchorBpm", a.bpm, nullptr);
    }
    if (const auto xml = state.createXml())
        copyXmlToBinary (*xml, data);
}

void Vocal08Processor::setStateInformation (const void* data, int size)
{
    const auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName (parameters.state.getType()))
        return;

    const auto state = juce::ValueTree::fromXml (*xml);
    parameters.replaceState (state);

    const auto path = state.getProperty ("source").toString();
    if (juce::File::isAbsolutePath (path))
    {
        const juce::ScopedLock lock (sourceLock);
        pendingFile = juce::File (path);
        pendingStart = state.getProperty ("start", 0.0);
        pendingAnchor = { state.getProperty ("anchored", false), state.getProperty ("anchorPpq", 0.0),
                          state.getProperty ("anchorBpm", 120.0) };
        hasPending = true;
    }
}

juce::AudioProcessorEditor* Vocal08Processor::createEditor() { return new Vocal08Editor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Vocal08Processor(); }
