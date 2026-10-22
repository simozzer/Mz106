// Mz106 - Created by Simon Moscrop
// Free software under the GNU AGPL v3; see LICENSE.

#include "Params.h"

namespace params
{

using S = j106::Settings;

const std::vector<Spec>& specs()
{
    static const std::vector<Spec> table = {
        // LFO
        { "lfoRate",   "LFO Rate",      &S::lfoRate },
        { "lfoDelay",  "LFO Delay",     &S::lfoDelay },

        // DCO
        { "range",     "DCO Range",     nullptr, &S::range, nullptr, { "16'", "8'", "4'" } },
        { "dcoLfo",    "DCO LFO",       &S::dcoLfo },
        { "pwm",       "DCO PWM",       &S::pwm },
        { "pwmMode",   "PWM Mode",      nullptr, &S::pwmMode, nullptr, { "LFO", "MAN" } },
        { "pulse",     "Pulse",         nullptr, nullptr, &S::pulse, { "Off", "On" } },
        { "saw",       "Saw",           nullptr, nullptr, &S::saw, { "Off", "On" } },
        { "sub",       "Sub Osc",       &S::sub },
        { "noise",     "Noise",         &S::noise },

        // HPF
        { "hpf",       "HPF",           nullptr, &S::hpf, nullptr, { "0", "1", "2", "3" } },

        // VCF
        { "envInvert", "VCF Env Polarity", nullptr, nullptr, &S::envInvert, { "+", "-" } },
        { "cutoff",    "VCF Freq",      &S::cutoff },
        { "res",       "VCF Res",       &S::res },
        { "vcfEnv",    "VCF Env",       &S::vcfEnv },
        { "vcfLfo",    "VCF LFO",       &S::vcfLfo },
        { "kybd",      "VCF Kybd",      &S::kybd },

        // VCA
        { "vcaMode",   "VCA Mode",      nullptr, &S::vcaMode, nullptr, { "ENV", "GATE" } },
        { "level",     "VCA Level",     &S::level },

        // ENV
        { "attack",    "Attack",        &S::attack },
        { "decay",     "Decay",         &S::decay },
        { "sustain",   "Sustain",       &S::sustain },
        { "release",   "Release",       &S::release },

        { "chorus",    "Chorus",        nullptr, &S::chorus, nullptr, { "Off", "I", "II" } },

        // the bender and performance
        { "bendDco",   "Bender DCO",    &S::bendDco },
        { "bendVcf",   "Bender VCF",    &S::bendVcf },
        { "bendLfo",   "Bender LFO",    &S::bendLfo },
        { "poly",      "Poly Mode",     nullptr, &S::poly, nullptr, { "Poly 1", "Poly 2" } },
        { "transpose", "Transpose",     nullptr, &S::transpose, nullptr, {}, -12.0f, 12.0f },

        // additions
        { "hiss",      "Chorus Hiss",   &S::hiss,   nullptr, nullptr, {}, 0.0f, 1.0f },
        { "spread",    "Voice Spread",  &S::spread, nullptr, nullptr, {}, 0.0f, 1.0f },
        { "volume",    "Volume",        &S::volume, nullptr, nullptr, {}, -40.0f, 12.0f },
    };
    return table;
}

int indexOf(const juce::String& id)
{
    const auto& t = specs();
    for (size_t i = 0; i < t.size(); ++i)
        if (id == t[i].id) return (int) i;
    return -1;
}

juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    const S defaults;

    for (const auto& p : specs())
    {
        const juce::ParameterID id { p.id, 1 };
        if (p.f != nullptr)
        {
            const bool percent = p.hi == 1.0f, decibels = juce::String(p.id) == "volume";
            layout.add(std::make_unique<juce::AudioParameterFloat>(
                id, p.name, juce::NormalisableRange<float>(p.lo, p.hi, 0.0f), defaults.*(p.f),
                juce::AudioParameterFloatAttributes().withStringFromValueFunction(
                    [percent, decibels] (float v, int)
                    {
                        if (percent)  return juce::String(juce::roundToInt(v * 100.0f)) + "%";
                        if (decibels) return juce::String(v, 1) + " dB";
                        return juce::String(v, 1);
                    })));
        }
        else if (p.choices.isEmpty())
        {
            layout.add(std::make_unique<juce::AudioParameterInt>(
                id, p.name, (int) p.lo, (int) p.hi, defaults.*(p.i),
                juce::AudioParameterIntAttributes().withStringFromValueFunction(
                    [] (int v, int) { return (v > 0 ? "+" : "") + juce::String(v); })));
        }
        else
        {
            const int def = p.i != nullptr ? defaults.*(p.i) : (defaults.*(p.b) ? 1 : 0);
            layout.add(std::make_unique<juce::AudioParameterChoice>(id, p.name, p.choices, def));
        }
    }
    return layout;
}

Reader::Reader(juce::AudioProcessorValueTreeState& state)
{
    for (const auto& p : specs())
        values.push_back(state.getRawParameterValue(p.id));
}

S Reader::read() const
{
    S s;
    const auto& t = specs();
    for (size_t k = 0; k < t.size(); ++k)
    {
        const float v = values[k]->load(std::memory_order_relaxed);
        if (t[k].f != nullptr)      s.*(t[k].f) = v;
        else if (t[k].i != nullptr) s.*(t[k].i) = juce::roundToInt(v);
        else                        s.*(t[k].b) = v >= 0.5f;
    }
    return s;
}

void write(const S& s, juce::AudioProcessorValueTreeState& state)
{
    for (const auto& p : specs())
    {
        auto* param = state.getParameter(p.id);
        if (param == nullptr) continue;
        float v = p.f != nullptr ? s.*(p.f) : p.i != nullptr ? (float) (s.*(p.i)) : (s.*(p.b) ? 1.0f : 0.0f);
        param->setValueNotifyingHost(param->convertTo0to1(v));
    }
}

} // namespace params
