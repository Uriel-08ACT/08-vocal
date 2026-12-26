#pragma once

// Offline reverse-reverb riser. Plain C++17, no JUCE, so it can be unit tested alone.
//
// The start of the vocal is reversed and fed into a reverb. Whatever rings out
// after it, reversed again, is a swell that ends exactly where the vocal begins.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <vector>

namespace riser
{
constexpr double pi = 3.14159265358979323846;

struct Stereo
{
    std::vector<float> left, right;

    std::size_t size() const { return left.size(); }
    bool empty() const { return left.empty(); }

    float peak() const
    {
        float p = 0.0f;
        for (std::size_t i = 0; i < size(); ++i)
            p = std::max ({ p, std::abs (left[i]), std::abs (right[i]) });
        return p;
    }
};

struct Settings
{
    double sampleRate = 44100.0;
    double bpm = 120.0;
    double beats = 2.0;        // riser length in quarter notes
    bool instrument = false;   // false: vocal texture, true: smooth wash

    // Effect amounts, 0 (off) to 1.
    float pitch = 0.0f;        // glide up into the vocal's own pitch, from up to two octaves below
    float filter = 0.0f;       // low-pass that opens towards the vocal
    float phone = 0.0f;
    float chorus = 0.0f;
    float drive = 0.0f;
    float tremolo = 0.0f;
};

inline std::size_t lengthInSamples (const Settings& s)
{
    return (std::size_t) std::llround (s.beats * 60.0 / s.bpm * s.sampleRate);
}

/** First sample at or after `from` that is within 40 dB of the source's peak. */
inline std::size_t findOnset (const Stereo& source, std::size_t from)
{
    const auto threshold = source.peak() * 0.01f;
    if (threshold <= 0.0f)
        return source.size();

    for (auto i = from; i < source.size(); ++i)
        if (std::max (std::abs (source.left[i]), std::abs (source.right[i])) >= threshold)
            return i;

    return source.size();
}

class Biquad
{
public:
    static Biquad lowPass (double rate, double freq)  { return make (rate, freq, false); }
    static Biquad highPass (double rate, double freq) { return make (rate, freq, true); }

    float process (float x)
    {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return (float) y;
    }

private:
    static Biquad make (double rate, double freq, bool high)
    {
        const double w = 2.0 * pi * std::min (freq, rate * 0.45) / rate;
        const double c = std::cos (w), alpha = std::sin (w) / std::sqrt (2.0), a0 = 1.0 + alpha;
        Biquad f;
        f.b1 = (high ? -(1.0 + c) : 1.0 - c) / a0;
        f.b0 = f.b2 = std::abs (f.b1) * 0.5;
        f.a1 = -2.0 * c / a0;
        f.a2 = (1.0 - alpha) / a0;
        return f;
    }

    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
};

/** Eight-line feedback delay network with a Hadamard matrix and input diffusion. */
class Reverb
{
public:
    Reverb (double rate, double rt60, double dampingHz)
    {
        constexpr std::array<double, 8> ms { 31.1, 37.3, 41.9, 47.7, 53.3, 61.7, 68.9, 79.3 };
        for (std::size_t i = 0; i < 8; ++i)
        {
            lines[i].assign ((std::size_t) (ms[i] * 0.001 * rate) + 1, 0.0f);
            gains[i] = (float) std::pow (10.0, -3.0 * (double) lines[i].size() / (rate * rt60));
        }

        constexpr std::array<double, 4> diffuserMs { 4.7, 7.9, 12.3, 19.1 };
        for (std::size_t i = 0; i < 4; ++i)
        {
            diffusers[0][i].assign ((std::size_t) (diffuserMs[i] * 0.001 * rate) + 1, 0.0f);
            diffusers[1][i].assign ((std::size_t) (diffuserMs[i] * 0.00107 * rate) + 1, 0.0f);
        }

        damping = (float) std::exp (-2.0 * pi * std::min (dampingHz, rate * 0.45) / rate);
    }

    void process (float& l, float& r)
    {
        const float inL = diffuse (0, l), inR = diffuse (1, r);

        std::array<float, 8> v {};
        for (std::size_t i = 0; i < 8; ++i)
        {
            lowpass[i] = lines[i][pos[i]] * (1.0f - damping) + lowpass[i] * damping;
            v[i] = lowpass[i] * gains[i];
        }

        l = (v[0] - v[2] + v[4] - v[6]) * 0.5f;
        r = (v[1] - v[3] + v[5] - v[7]) * 0.5f;

        for (std::size_t step = 1; step < 8; step *= 2)
            for (std::size_t i = 0; i < 8; ++i)
                if ((i & step) == 0)
                {
                    const float a = v[i], b = v[i + step];
                    v[i] = a + b;
                    v[i + step] = a - b;
                }

        for (std::size_t i = 0; i < 8; ++i)
        {
            lines[i][pos[i]] = v[i] * 0.35355339f + ((i & 1) == 0 ? inL : inR);
            pos[i] = (pos[i] + 1) % lines[i].size();
        }
    }

private:
    float diffuse (std::size_t channel, float x)
    {
        for (std::size_t i = 0; i < 4; ++i)
        {
            auto& buffer = diffusers[channel][i];
            auto& p = diffuserPos[channel][i];
            const float delayed = buffer[p];
            const float fed = x - 0.6f * delayed;
            buffer[p] = fed;
            p = (p + 1) % buffer.size();
            x = delayed + 0.6f * fed;
        }
        return x;
    }

    std::array<std::vector<float>, 8> lines;
    std::array<std::size_t, 8> pos {};
    std::array<float, 8> gains {}, lowpass {};
    std::array<std::array<std::vector<float>, 4>, 2> diffusers;
    std::array<std::array<std::size_t, 4>, 2> diffuserPos {};
    float damping = 0.0f;
};

namespace detail
{
template <typename Fn>
void forEachChannel (Stereo& audio, Fn&& fn)
{
    fn (audio.left, 0);
    fn (audio.right, 1);
}

inline void normalise (Stereo& audio, float target)
{
    const float p = audio.peak();
    if (p < 1.0e-6f)
        return;
    forEachChannel (audio, [g = target / p] (auto& ch, int) { for (auto& x : ch) x *= g; });
}

/** Glides from `amount` * 24 semitones below up to the original pitch at the very end.
    Reads backwards from the end, never faster than real time, so the audio always suffices. */
inline void applyPitchRise (Stereo& audio, float amount)
{
    const auto n = audio.size();
    forEachChannel (audio, [=] (auto& ch, int)
    {
        const auto in = ch;
        const auto at = [&] (std::size_t i) { return in[std::min (i, n - 1)]; };
        double position = (double) (n - 1);
        for (std::size_t i = n; i-- > 0;)
        {
            const auto whole = (std::size_t) position;
            const float t = (float) (position - (double) whole);
            const float a = at (whole > 0 ? whole - 1 : 0), b = at (whole), c = at (whole + 1), d = at (whole + 2);
            ch[i] = b + 0.5f * t * (c - a + t * (2.0f * a - 5.0f * b + 4.0f * c - d + t * (3.0f * (b - c) + d - a)));
            const double progress = (double) i / (double) n;
            position = std::max (0.0, position - std::pow (2.0, -2.0 * amount * (1.0 - progress)));
        }
    });
}

/** Resonant low-pass whose cutoff climbs exponentially to fully open at the end. */
inline void applyFilterRise (Stereo& audio, double rate, float amount)
{
    const auto n = audio.size();
    const double open = std::min (18000.0, rate * 0.42);
    forEachChannel (audio, [=] (auto& ch, int)
    {
        constexpr double k = 0.9;
        double g = 0.0, s1 = 0.0, s2 = 0.0;
        for (std::size_t i = 0; i < n; ++i)
        {
            if (i % 16 == 0)
            {
                const double closed = amount * (1.0 - (double) i / (double) n);
                g = std::tan (pi * open * std::pow (120.0 / open, closed) / rate);
            }
            const double high = (ch[i] - (g + k) * s1 - s2) / (1.0 + g * (g + k));
            const double band = g * high + s1;
            const double low = g * band + s2;
            s1 = g * high + band;
            s2 = g * band + low;
            ch[i] = (float) low;
        }
    });
}

inline void applyPhone (Stereo& audio, double rate, float amount)
{
    forEachChannel (audio, [=] (auto& ch, int)
    {
        std::array<Biquad, 4> filters { Biquad::highPass (rate, 450), Biquad::highPass (rate, 450),
                                        Biquad::lowPass (rate, 3000), Biquad::lowPass (rate, 3000) };
        for (auto& x : ch)
        {
            float wet = x;
            for (auto& f : filters)
                wet = f.process (wet);
            x += amount * (std::tanh (wet * 2.0f) * 0.7f - x);
        }
    });
}

inline void applyDrive (Stereo& audio, float amount)
{
    const float gain = 1.0f + 9.0f * amount;
    forEachChannel (audio, [gain] (auto& ch, int) { for (auto& x : ch) x = std::tanh (x * gain); });
}

inline void applyChorus (Stereo& audio, double rate, float amount)
{
    forEachChannel (audio, [=] (auto& ch, int channel)
    {
        const auto dry = ch;
        for (std::size_t i = 0; i < ch.size(); ++i)
        {
            float wet = 0.0f;
            for (int voice = 0; voice < 2; ++voice)
            {
                const double phase = 2.0 * pi * (0.6 + 0.25 * voice) * (double) i / rate + channel * pi * 0.5;
                const double at = (double) i - (0.012 + 0.007 * voice + 0.003 * std::sin (phase)) * rate;
                if (at < 0.0)
                    continue;
                const auto whole = (std::size_t) at;
                const float frac = (float) (at - (double) whole);
                wet += dry[whole] + frac * (dry[whole + 1] - dry[whole]);
            }
            ch[i] = (1.0f - 0.45f * amount) * dry[i] + 0.65f * amount * wet;
        }
    });
}

/** Sixteenth-note pulse, phase-locked to the end of the riser so it lands on the beat. */
inline void applyTremolo (Stereo& audio, const Settings& s)
{
    const double samplesPerPulse = 60.0 / s.bpm * s.sampleRate / 4.0;
    const auto n = audio.size();
    forEachChannel (audio, [=] (auto& ch, int)
    {
        for (std::size_t i = 0; i < n; ++i)
        {
            const double lfo = 0.5 + 0.5 * std::cos (2.0 * pi * (double) (n - i) / samplesPerPulse);
            ch[i] *= (float) (1.0 - s.tremolo * (1.0 - lfo));
        }
    });
}

/** Swell shape, plus short fades so neither edge clicks. */
inline void applyEnvelope (Stereo& audio, const Settings& s)
{
    const auto n = audio.size();
    const double fadeOut = std::min (0.004 * s.sampleRate, (double) n * 0.25);
    const double power = s.instrument ? 1.0 : 1.4;
    forEachChannel (audio, [=] (auto& ch, int)
    {
        for (std::size_t i = 0; i < n; ++i)
        {
            const double swell = std::pow ((double) i / (double) n, power);
            const double out = std::min (1.0, (double) (n - 1 - i) / fadeOut);
            ch[i] *= (float) (swell * out);
        }
    });
}
} // namespace detail

/** Renders a riser that leads into the first sound at or after `start`.
    Returns an empty result when there is nothing audible to work with. */
inline Stereo render (const Stereo& source, std::size_t start, const Settings& s)
{
    const auto n = lengthInSamples (s);
    const auto onset = findOnset (source, start);
    if (n < 8 || onset >= source.size())
        return {};

    const double seconds = (double) n / s.sampleRate;
    const auto wanted = (std::size_t) (std::clamp (seconds, 0.25, 1.5) * s.sampleRate);
    const auto head = std::min (wanted, source.size() - onset);

    Reverb reverb (s.sampleRate, std::max (0.6, seconds * 1.6), s.instrument ? 9000.0 : 6000.0);
    for (std::size_t i = head; i-- > 0;)
    {
        // Ease in at the cut, which is an arbitrary point inside the phrase.
        const float fade = std::min (1.0f, (float) (head - i) / (float) (0.01 * s.sampleRate));
        float l = source.left[onset + i] * fade, r = source.right[onset + i] * fade;
        reverb.process (l, r);
    }

    Stereo out;
    out.left.resize (n);
    out.right.resize (n);
    for (std::size_t i = n; i-- > 0;)
    {
        float l = 0.0f, r = 0.0f;
        reverb.process (l, r);
        out.left[i] = l;
        out.right[i] = r;
    }
    detail::normalise (out, 0.8f);

    if (! s.instrument)
    {
        // Vocal mode also blends in the reversed phrase itself for a recognisable texture.
        const float gain = 0.45f / std::max (1.0e-6f, source.peak());
        const auto used = std::min (head, n);
        for (std::size_t i = 0; i < used; ++i)
        {
            const float fade = std::min (1.0f, (float) (used - i) / (float) (0.02 * s.sampleRate));
            out.left[n - 1 - i]  += source.left[onset + i] * gain * fade;
            out.right[n - 1 - i] += source.right[onset + i] * gain * fade;
        }
    }

    if (s.pitch > 0.0f)   detail::applyPitchRise (out, s.pitch);
    if (s.filter > 0.0f)  detail::applyFilterRise (out, s.sampleRate, s.filter);
    if (s.phone > 0.0f)   detail::applyPhone (out, s.sampleRate, s.phone);
    if (s.drive > 0.0f)   detail::applyDrive (out, s.drive);
    if (s.chorus > 0.0f)  detail::applyChorus (out, s.sampleRate, s.chorus);
    if (s.tremolo > 0.0f) detail::applyTremolo (out, s);

    detail::applyEnvelope (out, s);
    detail::normalise (out, 0.7f);
    return out;
}
} // namespace riser
