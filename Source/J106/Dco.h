// Mz106 - Created by Simon Moscrop
// Free software under the GNU AGPL v3; see LICENSE.

#pragma once

#include "Dsp.h"

namespace j106
{

//
// THE DCO
//
// What made the Juno-106 a Juno rather than a Jupiter: its oscillators never drift. Each
// voice's sawtooth is an integrator - a current into a capacitor - reset by a counter -
// programmable timers dividing an 8 MHz clock down to the note. The counter decides WHEN the ramp
// resets, so the pitch is a crystal's; and the CPU sets the charging current from the note
// too, so the ramp reaches the same height whatever the pitch.
//
// That makes the pitch a whole number of clock ticks: 8 MHz over an integer. At the top of
// the keyboard the nearest integer is up to half a cent from the note - inaudible alone, but
// it is what the counter does, so it is modelled.
//
// The rest is derived as on most Roland voices of the time:
//   pulse   a comparator between the ramp and the PWM voltage
//   sub     a flip-flop clocked by the reset: a square an octave down, locked to the saw
//   noise   white, from its own source, mixed in by its own slider
//
// Every edge is band-limited with a polyBLEP placed at its exact fractional position, and the
// output runs one sample late so the correction can straddle the edge.
//
class Dco
{
public:
    static constexpr double Clock = 8.0e6;

    // the frequency the counter can actually make for the one asked for
    static double counted(double hz)
    {
        if (hz <= 0.0) return 0.0;
        const double n = std::floor(Clock / hz + 0.5);
        return Clock / (n < 2.0 ? 2.0 : n);
    }

    struct Levels { float saw = 0, pulse = 0, sub = 0; };

    void reset(float startPhase = 0.0f)
    {
        phase = startPhase;
        pulseHigh = phase < 0.5f;
        q = false;
        pending = 0;
    }

    // dt is frequency over sample rate; width is the pulse's duty, 0.05 to 0.5
    float process(float dt, float width, const Levels& L)
    {
        before = after = 0;
        const float oldSub = q ? 1.0f : -1.0f;

        // PWM moved the threshold across the ramp since the last sample: the comparator has
        // already flipped - a small step, put in the middle of the interval
        if (pulseHigh != (phase < width))
        {
            pulseHigh = ! pulseHigh;
            edge(L.pulse * (pulseHigh ? 2.0f : -2.0f), 0.5f);
        }

        float p = phase + dt;

        if (pulseHigh && phase < width && p >= width)
        {
            pulseHigh = false;
            edge(-2.0f * L.pulse, (p - width) / dt);
        }

        if (p >= 1.0f)
        {
            p -= 1.0f;
            const float d = p / dt;
            edge(-2.0f * L.saw, d);
            if (! pulseHigh)
            {
                pulseHigh = true;
                edge(2.0f * L.pulse, d);
            }
            q = ! q;
            edge(L.sub * ((q ? 1.0f : -1.0f) - oldSub), d);

            if (p >= width)
            {
                pulseHigh = false;
                edge(-2.0f * L.pulse, (p - width) / dt);
            }
        }
        phase = p;

        const float naive = L.saw * (2.0f * phase - 1.0f)
                          + L.pulse * (pulseHigh ? 1.0f : -1.0f)
                          + L.sub * (q ? 1.0f : -1.0f);
        const float out = pending + before;
        pending = naive + after;
        return out;
    }

private:
    void edge(float h, float d)
    {
        before += 0.5f * h * d * d;
        after  -= 0.5f * h * (1.0f - d) * (1.0f - d);
    }

    float phase = 0;
    bool  pulseHigh = true, q = false;
    float pending = 0, before = 0, after = 0;
};

} // namespace j106
