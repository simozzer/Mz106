// Mz106 - Created by Simon Moscrop
// Free software under the GNU AGPL v3; see LICENSE.

#pragma once

#include <juce_audio_utils/juce_audio_utils.h>

#include "J106/Engine.h"
#include "J106/Patch.h"
#include "Params.h"

#include <atomic>
#include <mutex>

//
// The plugin: one Juno-106 and its memory of 128 patches.
//
// THE PANEL is the parameters. Choosing a patch sets them as the 106 does - the sound jumps to
// the patch, and every slider then edits from there. WRITE puts the panel into a slot. A patch
// holds only what a 106 patch holds: the bender, POLY, TRANSPOSE and the additions stay as
// they are when another patch is chosen.
//
class Mz106Processor final : public juce::AudioProcessor, private juce::AsyncUpdater
{
public:
    Mz106Processor();
    ~Mz106Processor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;

    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 12.0; }

    int getNumPrograms() override { return 128; }
    int getCurrentProgram() override { return program; }
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState state;
    juce::MidiKeyboardState keyboardState;

    // ---- the memory: message thread only
    const j106::Bank& bank() const { return memory; }
    juce::String bankName() const  { return memoryName; }
    void factoryReset();
    bool loadSyx(const juce::File&, juce::String& message);
    bool saveBank(const juce::File&) const;
    bool savePatch(const juce::File&) const;
    void writeTo(int slot);                       // WRITE: the panel into a slot
    void setPatchName(const juce::String&);
    juce::String patchName() const { return name; }

    void holdButton(bool on) { holdWanted = on ? 1 : 0; }
    bool holding() const     { return holdOn.load(); }

    int changeCount() const { return changes.load(); }

private:
    void handle(const juce::MidiMessage&);
    void handleAsyncUpdate() override;
    void choose(int index);

    params::Reader reader;
    j106::Engine engine;

    j106::Bank memory;
    juce::String memoryName;
    int program = 0;
    juce::String name;

    std::atomic<int> pendingProgram { -1 }, holdWanted { -1 };
    std::atomic<bool> holdOn { false }, pedal { false };
    std::mutex sysexLock;
    std::vector<std::vector<uint8_t>> pendingSysex;
    std::atomic<int> changes { 0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Mz106Processor)
};
