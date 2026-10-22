// Mz106 - Created by Simon Moscrop
// Free software under the GNU AGPL v3; see LICENSE.

#pragma once

#include "Dsp.h"

#include <algorithm>

namespace j106
{

//
// THE CPU'S CLOCK
//
// On the Juno-106 the envelopes and the LFO are not circuits: the CPU computes them, and
// every voice's filter and VCA control voltages, a few hundred times a second, and writes them
// out through a DAC and a multiplexer to sample-and-holds. So they move in small steps - which
// you can hear as a faint zipper on a fast filter sweep with the resonance up, one of the
// 106's tells. Modelled: they are worked out once a tick and held, then smoothed by the
// sample-and-hold's RC as on the board.
//
// The tick rate is reasoned from the 106's scan rather than measured - about 4 ms - and the
// smoothing is about a millisecond.
//
constexpr float CpuTick = 1.0f / 240.0f;
constexpr float HoldSmoothing = 0.001f;

//
// THE ENVELOPE: one per voice, run by the CPU
//
// Attack 1.5 ms to 3 s, decay and release 1.5 ms to 12 s, as Roland's specification gives
// them, each slider an exponential law between its ends. The attack rises in a straight line;
// decay and release fall exponentially, as an RC would, the time being where they reach about
// 1% - so a long release really is long.
//
class Envelope
{
public:
    enum Stage { Idle, Attack, Decay, Sustain, Release };

    void setTimes(float a, float d, float s, float r)
    {
        attack = a; decay = d; sustainLevel = s; release = r;
    }

    void gate(bool on)
    {
        if (on) stage = Attack;
        else if (stage != Idle) stage = Release;
    }

    // one CPU tick
    float tick()
    {
        switch (stage)
        {
            case Attack:
                level += CpuTick / std::max(attack, 0.0015f);
                if (level >= 1.0f) { level = 1.0f; stage = Decay; }
                break;
            case Decay:
                level = sustainLevel + (level - sustainLevel) * fall(decay);
                if (std::fabs(level - sustainLevel) < 1.0e-4f) { level = sustainLevel; stage = Sustain; }
                break;
            case Sustain:
                level = sustainLevel;
                break;
            case Release:
                level *= fall(release);
                if (level < 1.0e-5f) { level = 0.0f; stage = Idle; }
                break;
            default:
                break;
        }
        return level;
    }

    bool active() const { return stage != Idle; }
    float value() const { return level; }

private:
    // the factor an exponential with this 1% time falls by in a tick
    static float fall(float time)
    {
        return std::exp(-CpuTick * 4.6f / std::max(time, 0.0015f));
    }

    Stage stage = Idle;
    float level = 0.0f;
    float attack = 0.0015f, decay = 0.1f, sustainLevel = 1.0f, release = 0.1f;
};

//
// THE LFO: one triangle for the whole instrument, also the CPU's
//
// 0.1 Hz to 30 Hz. DELAY holds it off after a key and then fades it in, over up to three
// seconds; the delay starts again only when a key is played with none held, so a legato
// line keeps its vibrato.
//
class Lfo
{
public:
    void setRate(float hz) { rate = hz; }
    void setDelay(float seconds) { delay = seconds; }

    void keyDown(bool firstKey)
    {
        if (firstKey) since = 0.0f;
    }

    // one CPU tick: the triangle, -1 to 1, already faded in
    float tick()
    {
        phase += rate * CpuTick;
        phase -= std::floor(phase);
        since += CpuTick;

        const float tri = phase < 0.5f ? 4.0f * phase - 1.0f : 3.0f - 4.0f * phase;

        // a delay of t: nothing for the first half of it, then a fade in over the second
        float fade = 1.0f;
        if (delay > 0.0f)
            fade = clamp((since - 0.5f * delay) / (0.5f * delay), 0.0f, 1.0f);

        return tri * fade;
    }

private:
    float rate = 1.0f, delay = 0.0f, phase = 0.0f, since = 1.0e6f;
};

} // namespace j106
