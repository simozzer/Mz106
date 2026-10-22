// Mz106 - Created by Simon Moscrop
// Free software under the GNU AGPL v3; see LICENSE.

#include "Engine.h"

#include <algorithm>
#include <cmath>

namespace j106
{

namespace
{
    // A slider as the CPU reads it: seven bits, 0 to 1. Moving one fast steps the sound - the
    // zipper a 106 has - rather than gliding.
    float q7(float panel)
    {
        return std::round(clamp(panel, 0.0f, 10.0f) / 10.0f * 127.0f) / 127.0f;
    }

    float expo(float x, float lo, float hi) { return lo * std::pow(hi / lo, x); }

    constexpr float OutputGain = 0.22f;
}

void Engine::prepare(double rate)
{
    hostRate = (float) rate;
    factor = hostRate <= 50000.0f ? 4 : (hostRate <= 100000.0f ? 2 : 1);
    rateInt = hostRate * (float) factor;

    decimator.prepare(factor, hostRate);
    hpf.prepare(hostRate);
    chorus.prepare(hostRate);
    smooth = onePoleCoef(HoldSmoothing, hostRate);

    //
    // THE VOICES' OWN DIFFERENCES. Six 80017As are six slightly different chips, and the
    // trimmers that matched them were set by hand: a 106's voices differ a little in cutoff,
    // a little less in level, and its envelopes - software, but driving slightly different
    // VCAs - a few percent in time. Fixed per voice, as on one machine; SPREAD scales them.
    //
    Random r(0x80017Au);
    for (auto& v : voices)
    {
        v.dco.reset(r.uniform());
        v.vcf.reset();
        v.cutoffOffset = r.bipolar() * 0.12f;    // octaves
        v.gainOffset   = r.bipolar() * 0.05f;    // about +-0.4 dB
        v.timeScale    = r.bipolar() * 0.04f;
        v.gate = v.held = false;
        v.note = -1;
        v.gain = v.gainTarget = 0;
    }
    tickLeft = 0;
}

void Engine::setSettings(const Settings& s)
{
    set = s;
    hpf.set(std::clamp(s.hpf, 0, 3));
}

// ------------------------------------------------------------------------------ the keys

//
// POLY 1 hands each new note to the next voice round, so every note's release rings on until
// the other five have been used. POLY 2 gives it the first voice not held, so a repeated
// note takes the same voice back and cuts its tail - tighter, for basses and stabs.
//
int Engine::pick()
{
    if (set.poly == Poly::Two)
    {
        for (int i = 0; i < Voices; ++i)
            if (! voices[(size_t) i].gate) return i;
    }
    else
    {
        for (int k = 0; k < Voices; ++k)
        {
            const int i = (nextVoice + k) % Voices;
            if (! voices[(size_t) i].gate) { nextVoice = (i + 1) % Voices; return i; }
        }
    }

    // all six held: the one struck longest ago
    int oldest = 0;
    for (int i = 1; i < Voices; ++i)
        if (voices[(size_t) i].age < voices[(size_t) oldest].age) oldest = i;
    return oldest;
}

void Engine::noteOn(int note)
{
    bool anyHeld = false;
    for (const auto& v : voices) anyHeld |= v.gate;
    lfo.keyDown(! anyHeld);

    // the same key again: its own voice
    for (auto& v : voices)
        if (v.gate && v.note == note) { v.env.gate(true); v.held = false; v.age = ++clock; return; }

    Voice& v = voices[(size_t) pick()];
    v.note = note;
    v.gate = true;
    v.held = false;
    v.age = ++clock;
    v.env.gate(true);
}

void Engine::noteOff(int note)
{
    for (auto& v : voices)
    {
        if (! v.gate || v.note != note) continue;
        if (holding) { v.held = true; continue; }
        v.gate = false;
        v.age = ++clock;
        v.env.gate(false);
    }
}

void Engine::hold(bool on)
{
    holding = on;
    if (on) return;
    for (auto& v : voices)
        if (v.held) { v.held = false; v.gate = false; v.age = ++clock; v.env.gate(false); }
}

void Engine::bend(float v)     { bendValue = clamp(v, -1.0f, 1.0f); }
void Engine::modLever(float v) { modValue = clamp(v, 0.0f, 1.0f); }

void Engine::allNotesOff()
{
    holding = false;
    for (auto& v : voices)
        if (v.gate) { v.gate = v.held = false; v.env.gate(false); }
}

void Engine::allSoundOff()
{
    allNotesOff();
    for (auto& v : voices) { v.env = Envelope(); v.gain = v.gainTarget = 0; v.vcf.reset(); }
}

// ------------------------------------------------------------------------------- the CPU

//
// One pass of the 106's CPU: the LFO, every envelope, and each voice's pitch, pulse width,
// cutoff and level, written out to be held until the next pass.
//
void Engine::cpuTick()
{
    const Settings& s = set;

    lfo.setRate(expo(q7(s.lfoRate), 0.1f, 30.0f));
    const float delay = q7(s.lfoDelay);
    lfo.setDelay(3.0f * delay * delay);
    const float lfoValue = lfo.tick();

    const float attack  = expo(q7(s.attack), 0.0015f, 3.0f);
    const float decay   = expo(q7(s.decay), 0.0015f, 12.0f);
    const float release = expo(q7(s.release), 0.0015f, 12.0f);
    const float sustain = q7(s.sustain);

    // pitch: the range, the transpose, the bender, and the LFO - its own slider plus whatever
    // pushing the lever adds
    const float rangeSemis = s.range == Range::Feet16 ? -12.0f : s.range == Range::Feet4 ? 12.0f : 0.0f;
    const float lfoDepth = std::min(1.0f, q7(s.dcoLfo) + q7(s.bendLfo) * modValue);
    const float pitchMod = 12.0f * lfoDepth * lfoDepth * lfoValue + 12.0f * q7(s.bendDco) * bendValue;

    // pulse width: from a square at 0 to a thin pulse at 10, or swept there by the LFO
    const float pw = q7(s.pwm);
    const float width = s.pwmMode == PwmMode::Manual ? 0.5f - 0.45f * pw
                                                     : 0.5f - 0.45f * pw * (0.5f + 0.5f * lfoValue);

    const float base = std::log2(5.0f) + q7(s.cutoff) * std::log2(20000.0f / 5.0f);
    const float envAmount = (s.envInvert ? -1.0f : 1.0f) * q7(s.vcfEnv) * 9.0f;
    const float level = std::pow(q7(s.level), 1.3f) * 1.6f;
    resonance = 4.8f * std::pow(q7(s.res), 1.1f);   // past 4 it rings: from about 9 on the slider

    int n = 0;
    for (auto& v : voices)
    {
        const float scale = 1.0f + v.timeScale * s.spread;
        v.env.setTimes(attack * scale, decay * scale, sustain, release * scale);
        const float e = v.env.tick();

        if (v.note >= 0)
        {
            const double semis = v.note + s.transpose + rangeSemis + pitchMod;
            const double hz = Dco::counted(440.0 * std::pow(2.0, (semis - 69.0) / 12.0));
            v.dt = (float) (hz / rateInt);
        }
        v.width = clamp(width, 0.05f, 0.5f);

        const float oct = base
                        + q7(s.kybd) * (float) (v.note - 60) / 12.0f
                        + envAmount * e
                        + q7(s.vcfLfo) * 4.0f * lfoValue
                        + q7(s.bendVcf) * 4.0f * bendValue
                        + v.cutoffOffset * s.spread;
        v.cutoffTarget = clamp(std::exp2(oct), 5.0f, rateInt * 0.45f);

        const float vca = s.vcaMode == VcaMode::Gate ? (v.gate ? 1.0f : 0.0f) : e;
        v.gainTarget = level * vca * (1.0f + v.gainOffset * s.spread);

        if (v.env.active() || v.gate || v.gain > 1.0e-4f) ++n;
    }
    sounding.store(n, std::memory_order_relaxed);
}

float Engine::voiceSample(Voice& v, float noise)
{
    Dco::Levels L;
    L.saw = set.saw ? 0.6f : 0.0f;
    L.pulse = set.pulse ? 0.6f : 0.0f;
    L.sub = 0.6f * q7(set.sub);

    // the noise slider, and under everything the circuit's own noise - far below hearing, but
    // it is what starts a self-oscillating filter ringing with no oscillator to play it
    const float x = v.dco.process(v.dt, v.width, L) + noise * (0.8f * q7(set.noise) + 1.0e-4f);
    return v.vcf.process(x, v.g, resonance) * v.gain;
}

void Engine::render(float* left, float* right, int n)
{
    const float gain = std::pow(10.0f, set.volume / 20.0f);
    for (int i = 0; i < n; ++i)
    {
        tickLeft -= 1.0f / hostRate;
        if (tickLeft <= 0.0f)
        {
            cpuTick();
            tickLeft += CpuTick;
        }

        // the sample-and-holds' RC, once a host sample
        for (auto& v : voices)
        {
            v.cutoff += (v.cutoffTarget - v.cutoff) * smooth;
            v.gain += (v.gainTarget - v.gain) * smooth;
            v.g = std::tan((float) pi * v.cutoff / rateInt);
        }

        for (int r = 0; r < factor; ++r)
        {
            const float noise = random.noise();
            float mix = 0.0f;
            for (auto& v : voices)
                if (v.gain > 1.0e-5f || v.gainTarget > 0.0f) mix += voiceSample(v, noise);
            decimator.push(mix);
        }

        const float mono = hpf.process(decimator.output()) * OutputGain;
        float l = mono, r = mono;
        if (set.chorus != Chorus::Off)
            chorus.process(mono, set.chorus, set.hiss, l, r);

        left[i] = l * gain;
        if (right != nullptr) right[i] = r * gain;
    }
}

} // namespace j106
