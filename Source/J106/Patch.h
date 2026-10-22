// Mz106 - Created by Simon Moscrop
// Free software under the GNU AGPL v3; see LICENSE.

#pragma once

#include "Settings.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace j106
{

//
// A Juno-106 patch, as the machine stores and sends it: sixteen slider values, 0 to 127, and
// two bytes of switches. That is all a patch is on a 106 - no name - so a name lives beside
// it here, for the panel, and goes nowhere near a dump.
//
//   sliders, in order: LFO rate, LFO delay, DCO LFO, DCO PWM, noise, VCF freq, VCF res,
//   VCF env, VCF LFO, VCF kybd, VCA level, attack, decay, sustain, release, sub
//
//   switches 1, bit 0 up: 16', 8', 4' (one of the three), pulse, saw, chorus OFF, chorus I
//   (0 is II) - so chorus is on when bit 5 is clear
//
//   switches 2, bit 0 up: PWM manual (0 is LFO), env polarity - (0 is +), VCA gate (0 is
//   env), then the HPF in two bits, inverted: 3 is position 0, 0 is position 3
//
// The bit layout is the one published for the 106's MIDI dump (ST-Log, June 1989).
//
struct Patch
{
    std::array<uint8_t, 16> slider {};
    uint8_t sw1 = 0, sw2 = 0;
    std::string name;

    // the panel's settings, and back: only what a patch holds
    void applyTo(Settings& s) const;
    static Patch from(const Settings& s, const std::string& name = {});

    bool sameSound(const Patch& o) const { return slider == o.slider && sw1 == o.sw1 && sw2 == o.sw2; }
};

// A bank as the 106 numbers it: groups A and B, banks 1-8, patches 1-8 - 128 in all.
struct Bank
{
    std::array<Patch, 128> patches;
    static std::string number(int index);   // "A11" .. "B88"
};

//
// .syx in and out.
//
// Read: any number of 106 patch dumps (F0 41 30 0n pp ... F7), each going into the slot its
// pp names, or the bare 18 bytes of patches one after another. A single patch says count 1
// and lands in slot 0. Parameter changes (F0 41 32 0n pp vv F7) are read by applyParameter,
// as the engine receives them live.
//
bool readSysex(const uint8_t* data, size_t size, Bank& out, int& count, std::string& error);
std::vector<uint8_t> bankSysex(const Bank& b);
std::vector<uint8_t> patchSysex(const Patch& p, int slot = 0);

// one live parameter change: p 0-15 a slider, 16 and 17 the switch bytes
void applyParameter(Settings& s, int p, int value);

} // namespace j106
