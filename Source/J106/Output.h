// Mz106 - Created by Simon Moscrop
// Free software under the GNU AGPL v3; see LICENSE.

#pragma once

#include "Dsp.h"

#include <vector>

namespace j106
{

//
// THE HPF: after the six voices are mixed, before the chorus - one for the whole instrument
//
// A four-position switch rather than a knob. 1 is flat; 2 and 3 take the bottom away; 0, the
// one people forget, BOOSTS it. The corner frequencies are reasoned from the 106's network
// rather than measured: a gentle shelf of about 4 dB under 100 Hz at 0, and first-order cuts
// at about 240 Hz and 720 Hz at 2 and 3.
//
class Hpf
{
public:
    void prepare(float sampleRate) { fs = sampleRate; set(position); }

    void set(int pos)
    {
        position = pos;
        const float corner = pos == 0 ? 100.0f : pos == 2 ? 240.0f : pos == 3 ? 720.0f : 20.0f;
        a = std::exp(-2.0f * (float) pi * corner / fs);
    }

    float process(float x)
    {
        lp = (1.0f - a) * x + a * lp;              // the bottom of the signal
        switch (position)
        {
            case 0:  return x + 0.58f * lp;          // about +4 dB below the corner
            case 2:
            case 3:  return x - lp;
            default: return x;
        }
    }

private:
    float fs = 48000.0f, a = 0.0f, lp = 0.0f;
    int position = 1;
};

//
// THE CHORUS: two bucket-brigade delays, an MN3009 each, swept in opposite directions by one
// triangle
//
// It is half the 106's sound: a dry signal down the middle, and on each side a copy delayed
// by a few milliseconds that moves - left one way, right the other - so a single note spreads
// into a wide, shimmering stereo. Chorus I sweeps slowly, II faster; the delay sweeps between
// about 1.7 and 5.4 ms, the figures published for the Juno chorus, not measured here.
//
// A bucket brigade is a crude thing, and it is heard: each side is filtered before and after
// the chip to hide the clocking, which takes the top off the wet signal, and the chip hisses.
// The 106's chorus hiss is famous - it is there whenever the chorus is on, playing or not.
// HISS (an addition) turns it down; at 1 it is the machine's.
//
class BbdChorus
{
public:
    void prepare(float sampleRate)
    {
        fs = sampleRate;
        line.assign((size_t) (fs * 0.02f) + 4, 0.0f);
        write = 0;
        lpA = std::exp(-2.0f * (float) pi * 8000.0f / fs);   // the anti-alias and smoothing filters
        hissA = std::exp(-2.0f * (float) pi * 6000.0f / fs);
        for (auto& s : side) s = {};
    }

    // mode: Chorus::I or II; hiss 0..1. Writes left and right from the mono input.
    void process(float x, int mode, float hiss, float& left, float& right)
    {
        const float rate = mode == 1 ? 0.513f : 0.863f;
        phase += rate / fs;
        phase -= std::floor(phase);
        const float tri = phase < 0.5f ? 4.0f * phase - 1.0f : 3.0f - 4.0f * phase;

        // both chips are fed the same, filtered signal
        pre = (1.0f - lpA) * x + lpA * pre;
        pre2 = (1.0f - lpA) * pre + lpA * pre2;
        line[(size_t) write] = pre2;

        const float centre = 3.5e-3f, swing = 1.85e-3f;
        float out[2];
        for (int c = 0; c < 2; ++c)
        {
            const float d = (centre + (c == 0 ? swing : -swing) * tri) * fs;
            float wet = read(d);

            // the chip's own noise, and the filter after it
            hissState[c] = (1.0f - hissA) * random.noise() + hissA * hissState[c];
            wet += hiss * 0.0012f * hissState[c];

            side[c].a = (1.0f - lpA) * wet + lpA * side[c].a;
            side[c].b = (1.0f - lpA) * side[c].a + lpA * side[c].b;
            out[c] = side[c].b;
        }

        if (++write >= (int) line.size()) write = 0;

        left  = x + out[0];
        right = x + out[1];
    }

private:
    float read(float delaySamples) const
    {
        float pos = (float) write - delaySamples;
        while (pos < 0.0f) pos += (float) line.size();
        const int i = (int) pos;
        const float f = pos - (float) i;
        const float a = line[(size_t) i];
        const float b = line[(size_t) ((i + 1) % (int) line.size())];
        return a + (b - a) * f;
    }

    struct Side { float a = 0, b = 0; };

    float fs = 48000.0f, lpA = 0, hissA = 0, phase = 0, pre = 0, pre2 = 0;
    float hissState[2] {};
    Side side[2];
    std::vector<float> line;
    int write = 0;
    Random random { 0x106106u };
};

} // namespace j106
