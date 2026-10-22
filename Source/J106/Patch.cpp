// Mz106 - Created by Simon Moscrop
// Free software under the GNU AGPL v3; see LICENSE.

#include "Patch.h"

#include <algorithm>
#include <cmath>

namespace j106
{

namespace
{
    // a slider's 0..10 as the 106's 0..127, and back
    uint8_t toByte(float v)  { return (uint8_t) std::clamp((int) std::lround(v / 10.0f * 127.0f), 0, 127); }
    float   toPanel(int b)   { return (float) std::clamp(b, 0, 127) / 127.0f * 10.0f; }

    float Settings::* const sliders[16] = {
        &Settings::lfoRate, &Settings::lfoDelay, &Settings::dcoLfo, &Settings::pwm, &Settings::noise,
        &Settings::cutoff, &Settings::res, &Settings::vcfEnv, &Settings::vcfLfo, &Settings::kybd,
        &Settings::level, &Settings::attack, &Settings::decay, &Settings::sustain, &Settings::release,
        &Settings::sub
    };

    void applySwitches1(Settings& s, int b)
    {
        s.range  = (b & 4) ? Range::Feet4 : (b & 1) ? Range::Feet16 : Range::Feet8;
        s.pulse  = (b >> 3) & 1;
        s.saw    = (b >> 4) & 1;
        s.chorus = ((b >> 5) & 1) ? Chorus::Off : ((b >> 6) & 1) ? Chorus::I : Chorus::II;
    }

    void applySwitches2(Settings& s, int b)
    {
        s.pwmMode   = (b & 1) ? PwmMode::Manual : PwmMode::Lfo;
        s.envInvert = (b >> 1) & 1;
        s.vcaMode   = ((b >> 2) & 1) ? VcaMode::Gate : VcaMode::Env;
        s.hpf       = 3 - ((b >> 3) & 3);
    }
}

void Patch::applyTo(Settings& s) const
{
    for (int i = 0; i < 16; ++i) s.*sliders[i] = toPanel(slider[(size_t) i]);
    applySwitches1(s, sw1);
    applySwitches2(s, sw2);
}

Patch Patch::from(const Settings& s, const std::string& n)
{
    Patch p;
    for (int i = 0; i < 16; ++i) p.slider[(size_t) i] = toByte(s.*sliders[i]);

    p.sw1 = (uint8_t) ((s.range == Range::Feet16 ? 1 : s.range == Range::Feet4 ? 4 : 2)
          | (s.pulse ? 8 : 0) | (s.saw ? 16 : 0)
          | (s.chorus == Chorus::Off ? 32 : 0) | (s.chorus == Chorus::I ? 64 : 0));
    p.sw2 = (uint8_t) ((s.pwmMode == PwmMode::Manual ? 1 : 0) | (s.envInvert ? 2 : 0)
          | (s.vcaMode == VcaMode::Gate ? 4 : 0) | ((3 - std::clamp(s.hpf, 0, 3)) << 3));
    p.name = n;
    return p;
}

std::string Bank::number(int index)
{
    index = std::clamp(index, 0, 127);
    std::string s;
    s += index < 64 ? 'A' : 'B';
    s += (char) ('1' + (index % 64) / 8);
    s += (char) ('1' + index % 8);
    return s;
}

void applyParameter(Settings& s, int p, int value)
{
    if (p >= 0 && p < 16) s.*sliders[p] = toPanel(value);
    else if (p == 16)     applySwitches1(s, value);
    else if (p == 17)     applySwitches2(s, value);
}

bool readSysex(const uint8_t* data, size_t size, Bank& out, int& count, std::string& error)
{
    count = 0;

    for (size_t at = 0; at + 23 <= size; ++at)
    {
        if (data[at] != 0xF0 || data[at + 1] != 0x41 || data[at + 2] != 0x30) continue;
        const int slot = data[at + 4] & 127;
        Patch& p = out.patches[(size_t) slot];
        for (int i = 0; i < 16; ++i) p.slider[(size_t) i] = data[at + 5 + i] & 127;
        p.sw1 = data[at + 21] & 127;
        p.sw2 = data[at + 22] & 127;
        if (p.name.empty()) p.name = "PATCH " + Bank::number(slot);
        ++count;
        at += 23;
    }
    if (count > 0) return true;

    // bare patches, 18 bytes each
    if (size >= 18 && size % 18 == 0 && size / 18 <= 128)
    {
        for (size_t i = 0; i < size / 18; ++i)
        {
            Patch& p = out.patches[i];
            for (int k = 0; k < 16; ++k) p.slider[(size_t) k] = data[i * 18 + (size_t) k] & 127;
            p.sw1 = data[i * 18 + 16] & 127;
            p.sw2 = data[i * 18 + 17] & 127;
            p.name = "PATCH " + Bank::number((int) i);
            ++count;
        }
        return true;
    }

    error = "not a Juno-106 patch or bank";
    return false;
}

std::vector<uint8_t> patchSysex(const Patch& p, int slot)
{
    std::vector<uint8_t> s { 0xF0, 0x41, 0x30, 0x00, (uint8_t) (slot & 127) };
    s.insert(s.end(), p.slider.begin(), p.slider.end());
    s.push_back(p.sw1);
    s.push_back(p.sw2);
    s.push_back(0xF7);
    return s;
}

std::vector<uint8_t> bankSysex(const Bank& b)
{
    std::vector<uint8_t> s;
    for (int i = 0; i < 128; ++i)
    {
        const auto one = patchSysex(b.patches[(size_t) i], i);
        s.insert(s.end(), one.begin(), one.end());
    }
    return s;
}

} // namespace j106
