#include "RiserEngine.h"

#include <cstdio>
#include <cstdlib>

static int failures = 0;

static void check (bool ok, const char* what, int variant)
{
    if (! ok)
    {
        std::printf ("FAIL [%d]: %s\n", variant, what);
        ++failures;
    }
}

static double energy (const std::vector<float>& x, double from, double to)
{
    double sum = 0.0;
    for (auto i = (std::size_t) (from * (double) x.size()); i < (std::size_t) (to * (double) x.size()); ++i)
        sum += (double) x[i] * x[i];
    return sum;
}

static riser::Stereo voice (double rate, double silence, double seconds)
{
    riser::Stereo s;
    for (std::size_t i = 0; i < (std::size_t) ((silence + seconds) * rate); ++i)
    {
        const double t = (double) i / rate - silence;
        double x = 0.0;
        if (t >= 0.0)
            for (int h = 1; h < 12; ++h)
                x += std::sin (2.0 * riser::pi * 180.0 * h * t) / h * 0.3 * (0.6 + 0.4 * std::sin (25.0 * t));
        s.left.push_back ((float) x);
        s.right.push_back ((float) x);
    }
    return s;
}

int main()
{
    int variant = 0;
    for (double rate : { 44100.0, 48000.0, 96000.0 })
    {
        const auto source = voice (rate, 0.5, 0.8);
        for (double beats : { 1.0, 2.0, 4.0, 8.0 })
            for (int flags = 0; flags < 32; ++flags)
            {
                if (rate > 50000.0 && flags % 31 != 0)
                    continue;
                riser::Settings s;
                s.sampleRate = rate;
                s.bpm = 140.0;
                s.beats = beats;
                s.instrument = flags & 1;
                s.phone = flags & 2;
                s.chorus = flags & 4;
                s.drive = flags & 8;
                s.tremolo = flags & 16;

                const auto out = riser::render (source, 0, s);
                ++variant;
                check (out.size() == (std::size_t) std::llround (beats * 60.0 / 140.0 * rate), "exact musical length", variant);
                bool finite = true;
                for (std::size_t i = 0; i < out.size(); ++i)
                    finite = finite && std::isfinite (out.left[i]) && std::isfinite (out.right[i]);
                check (finite, "finite output", variant);
                check (std::abs (out.peak() - 0.7f) < 0.001f, "normalised peak", variant);
                check (energy (out.left, 0.66, 1.0) > 4.0 * energy (out.left, 0.0, 0.33), "energy rises", variant);
                check (energy (out.left, 0.0, 0.33) > 0.0, "swell starts early", variant);
                check (std::abs (out.left.front()) < 1e-3f && std::abs (out.left.back()) < 1e-3f, "no edge clicks", variant);
            }
    }

    const auto source = voice (44100.0, 0.5, 0.8);
    const auto onset = riser::findOnset (source, 0);
    check (onset >= 22050 && onset < 22100, "onset skips silence", 0);
    riser::Settings s;
    check (riser::render (source, source.size(), s).empty(), "start past the end", 0);
    check (riser::render ({}, 0, s).empty(), "empty source", 0);
    riser::Stereo silent;
    silent.left.assign (1000, 0.0f);
    silent.right.assign (1000, 0.0f);
    check (riser::render (silent, 0, s).empty(), "silent source", 0);
    check (! riser::render (voice (44100.0, 0.0, 0.01), 0, s).empty(), "very short source", 0);

    std::printf ("%d variants, %d failures\n", variant, failures);
    return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
