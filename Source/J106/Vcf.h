// Mz106 - Created by Simon Moscrop
// Free software under the GNU AGPL v3; see LICENSE.

#pragma once

#include "Dsp.h"

namespace j106
{

//
// THE VCF: the filter half of the 80017A voice chip
//
// Each Juno-106 voice is one 80017A, a filter and a VCA in a block of epoxy - the part that
// fails on old 106s. The filter inside is the same design Roland used in the IR3109: four OTA
// integrators, each a one-pole lowpass whose OTA saturates on the difference between its input
// and output,
//
//      dy/dt = wc * tanh(in - y)
//
// four of them in a row for 24 dB an octave, and resonance as feedback from the last to the
// first. Unlike the SH-101's, the 106's resonance has no compensation round it: the feedback
// is taken from the output and subtracted at the input and that is all, so as resonance
// rises the passband sinks - the thin, hollow bass of a 106 with the resonance up, which is
// part of its sound. At the top it whistles on its own, the feedback limited by the OTAs'
// own saturation.
//
// Solved as four trapezoidal one-poles with the feedback loop solved for each sample, the
// nonlinearities linearised round the last sample's operating point - which at the engine's
// oversampled rate is indistinguishable from iterating to convergence.
//
class Vcf
{
public:
    void reset()
    {
        for (auto& v : s) v = 0;
        for (auto& v : diff) v = 0;
        y4 = 0;
    }

    // g = tan(pi * fc / fs); k = feedback, self-oscillating from about 4
    float process(float x, float g, float k)
    {
        float G[4], S[4];
        for (int i = 0; i < 4; ++i)
        {
            const float gi = g * softClipGain(diff[i]);
            G[i] = gi / (1.0f + gi);
            S[i] = s[i] / (1.0f + gi);
        }

        const float Gt = G[0] * G[1] * G[2] * G[3];
        const float St = ((S[0] * G[1] + S[1]) * G[2] + S[2]) * G[3] + S[3];

        // the loop u = x - k * limit(y4), solved for this sample
        const float lg = limitGain(y4);
        const float est = (Gt * x + St) / (1.0f + k * lg * Gt);
        float u = x - k * limit(est);

        for (int i = 0; i < 4; ++i)
        {
            const float y = G[i] * u + S[i];
            diff[i] = u - y;
            s[i] = 2.0f * y - s[i];
            u = y;
        }
        y4 = u;
        return y4;
    }

private:
    // the feedback's own saturation, which sets how loud self-oscillation runs
    static float limit(float y)     { return softClip(y * 1.4f) * (1.0f / 1.4f); }
    static float limitGain(float y) { return softClipGain(y * 1.4f); }

    float s[4] {}, diff[4] {};
    float y4 = 0;
};

} // namespace j106
