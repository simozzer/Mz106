// Mz106 - Created by Simon Moscrop
// Free software under the GNU AGPL v3; see LICENSE.

#pragma once

namespace j106
{

namespace Range   { enum { Feet16, Feet8, Feet4 }; }
namespace PwmMode { enum { Lfo, Manual }; }
namespace VcaMode { enum { Env, Gate }; }
namespace Chorus  { enum { Off, I, II }; }
namespace Poly    { enum { One, Two }; }

//
// The Juno-106's panel, as the engine reads it. Sliders are 0 to 10, as printed; the engine
// takes each through the 106's own seven bits before it uses it - the CPU reads every slider
// with a 7-bit converter, so a slider has 128 places, not a continuum.
//
struct Settings
{
    // LFO
    float lfoRate  = 5.0f;
    float lfoDelay = 0.0f;

    // DCO
    int   range    = Range::Feet8;
    float dcoLfo   = 0.0f;
    float pwm      = 0.0f;
    int   pwmMode  = PwmMode::Lfo;
    bool  pulse    = false;
    bool  saw      = true;
    float sub      = 0.0f;
    float noise    = 0.0f;

    // HPF: 0 boosts the bass, 1 is flat, 2 and 3 cut it
    int   hpf      = 1;

    // VCF
    float cutoff   = 10.0f;
    float res      = 0.0f;
    bool  envInvert = false;
    float vcfEnv   = 0.0f;
    float vcfLfo   = 0.0f;
    float kybd     = 0.0f;

    // VCA
    int   vcaMode  = VcaMode::Env;
    float level    = 5.0f;

    // ENV
    float attack   = 0.0f;
    float decay    = 3.0f;
    float sustain  = 10.0f;
    float release  = 2.0f;

    int   chorus   = Chorus::II;

    // the bender, and the performance section
    float bendDco  = 2.0f;       // how far the lever bends the pitch: 0 to 10, up to an octave
    float bendVcf  = 0.0f;
    float bendLfo  = 5.0f;       // how much LFO pushing the lever away adds
    int   poly     = Poly::One;
    int   transpose = 0;         // semitones, -12 to +12

    // ADDITIONS - not on the 106: how much of its character to keep. 1 is the machine's.
    float hiss     = 1.0f;       // the chorus's BBD noise
    float spread   = 1.0f;       // the voices' differences from each other
    float volume   = 0.0f;       // dB
};

} // namespace j106
