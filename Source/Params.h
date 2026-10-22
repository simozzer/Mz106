// Mz106 - Created by Simon Moscrop
// Free software under the GNU AGPL v3; see LICENSE.

#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "J106/Settings.h"

#include <vector>

namespace params
{

//
// One row per control on the panel: its parameter ID, the name a host shows, and the field of
// j106::Settings it drives - a slider (0 to 10 unless lo and hi say otherwise), or a switch
// with its positions, first to last. The layout, the reader and the patches all work from this.
//
// IDs are saved in every host project. Never rename one.
//
struct Spec
{
    const char* id;
    const char* name;
    float j106::Settings::* f = nullptr;
    int   j106::Settings::* i = nullptr;
    bool  j106::Settings::* b = nullptr;
    juce::StringArray choices = {};
    float lo = 0.0f, hi = 10.0f;
};

const std::vector<Spec>& specs();
int indexOf(const juce::String& id);

juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

// Reads every parameter into Settings, from the audio thread, without a lookup by name.
class Reader
{
public:
    explicit Reader(juce::AudioProcessorValueTreeState& state);
    j106::Settings read() const;

private:
    std::vector<std::atomic<float>*> values;
};

// Settings into the parameters: a patch chosen, a dump received.
void write(const j106::Settings& s, juce::AudioProcessorValueTreeState& state);

} // namespace params
