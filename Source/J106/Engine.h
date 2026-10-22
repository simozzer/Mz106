// Mz106 - Created by Simon Moscrop
// Free software under the GNU AGPL v3; see LICENSE.

#pragma once

#include "Dco.h"
#include "Decimator.h"
#include "Modulators.h"
#include "Output.h"
#include "Settings.h"
#include "Vcf.h"

#include <array>
#include <atomic>

namespace j106
{

//
// One Juno-106: six voices, each a DCO, an 80017A's filter and VCA, and an envelope; the LFO,
// the HPF and the chorus shared; and the CPU that runs the envelopes and LFO and assigns the
// keys. Called from the audio thread, except activeVoices.
//
class Engine
{
public:
    static constexpr int Voices = 6;

    void prepare(double hostSampleRate);
    void setSettings(const Settings& s);

    void noteOn(int note);
    void noteOff(int note);
    void hold(bool on);              // the HOLD button, or a sustain pedal
    void bend(float v);              // the bender, -1 to +1
    void modLever(float v);          // the bender pushed away, 0 to 1: adds LFO
    void allNotesOff();
    void allSoundOff();

    void render(float* left, float* right, int n);

    int activeVoices() const { return sounding.load(std::memory_order_relaxed); }

private:
    struct Voice
    {
        Dco dco;
        Vcf vcf;
        Envelope env;
        int  note = -1;
        bool gate = false, held = false;
        uint64_t age = 0;               // when it was struck, or let go
        float cutoffOffset = 0, gainOffset = 1, timeScale = 1;   // what makes this voice its own

        // the CPU's outputs, held between ticks and smoothed by the sample-and-hold's RC
        float dt = 0, width = 0.5f, cutoffTarget = 1000, gainTarget = 0;
        float cutoff = 1000, gain = 0;
        float g = 0.01f;                // the filter's coefficient for this host sample
    };

    void cpuTick();
    float voiceSample(Voice& v, float noise);
    int pick();

    Settings set;
    std::array<Voice, Voices> voices;
    Lfo lfo;
    Hpf hpf;
    BbdChorus chorus;
    Decimator decimator;
    Random random { 0x10600001u };

    int factor = 4;
    float hostRate = 48000, rateInt = 192000;
    float tickLeft = 0;
    float smooth = 0;               // the sample-and-hold's RC, per host sample

    float resonance = 0;            // the filter's feedback, from the RES slider
    float bendValue = 0, modValue = 0;
    bool  holding = false;
    int   nextVoice = 0;
    uint64_t clock = 0;
    std::atomic<int> sounding { 0 };
};

} // namespace j106
