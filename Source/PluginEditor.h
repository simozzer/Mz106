// Mz106 - Created by Simon Moscrop
// Free software under the GNU AGPL v3; see LICENSE.

#pragma once

#include <juce_audio_utils/juce_audio_utils.h>

#include "PluginProcessor.h"

#include <memory>
#include <vector>

//
// The panel, as the Juno-106 lays it out: LFO, DCO, HPF, VCF, VCA, ENV and CHORUS left to right,
// each section's sliders under a coloured strip; the patch buttons and the bender's section
// below; HISS and SPREAD in violet, being additions.
//

class Look final : public juce::LookAndFeel_V4
{
public:
    Look();

    void drawLinearSlider(juce::Graphics&, int x, int y, int width, int height,
                          float sliderPos, float minSliderPos, float maxSliderPos,
                          juce::Slider::SliderStyle, juce::Slider&) override;
    void drawButtonBackground(juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    void drawButtonText(juce::Graphics&, juce::TextButton&, bool, bool) override;
    juce::Font getComboBoxFont(juce::ComboBox&) override { return juce::FontOptions(13.0f, juce::Font::bold); }
    juce::Font getPopupMenuFont() override               { return juce::FontOptions(13.0f); }

    static const juce::Colour panel, strip, legend, dim, led, addition, lcd, lcdText;
};

// A vertical slider and its legend, bound to a parameter.
class Fader final : public juce::Component
{
public:
    Fader(Mz106Processor&, const char* id, const juce::String& legend, const juce::String& tip,
          juce::Colour cap = juce::Colours::white);
    void paint(juce::Graphics&) override;
    void resized() override;

private:
    juce::Slider slider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    juce::String legend;
};

// Buttons that are the positions of one switch: each lights when the parameter is at it.
// With `canBeOff`, pressing the lit one sets position 0 (the 106's chorus buttons).
class Choice final : public juce::Component, private juce::Timer
{
public:
    Choice(Mz106Processor&, const char* id, juce::StringArray labels, std::vector<int> positions,
           const juce::String& legend, const juce::String& tip, bool canBeOff = false, bool vertical = false);
    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    juce::RangedAudioParameter* param;
    std::vector<std::unique_ptr<juce::TextButton>> buttons;
    std::vector<int> positions;
    juce::String legend;
    bool canBeOff, vertical;
};

class Section final : public juce::Component
{
public:
    Section(const juce::String& title, juce::Colour colour) : title(title), colour(colour) {}
    void paint(juce::Graphics&) override;
    juce::Rectangle<int> inner() const { return getLocalBounds().reduced(8).withTrimmedTop(22); }

private:
    juce::String title;
    juce::Colour colour;
};

class Panel final : public juce::Component, private juce::Timer
{
public:
    explicit Panel(Mz106Processor&);
    ~Panel() override;

    static constexpr int designWidth = 1400, designHeight = 740;

    void paint(juce::Graphics&) override;
    void paintOverChildren(juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void choose(int group, int bank, int number);
    void loadMenu();
    void saveMenu();
    void writeMenu();

    Fader& fader(Section&, const char* id, const char* legend, const char* tip, juce::Colour cap = juce::Colours::white);
    Choice& choice(Section&, const char* id, juce::StringArray labels, std::vector<int> positions,
                   const char* legend, const char* tip, bool canBeOff = false, bool vertical = false);

    Mz106Processor& processor;
    Look look;
    juce::TooltipWindow tooltips { this, 600 };

    Section lfo { "LFO", juce::Colour(0xffd84a3a) }, dco { "DCO", juce::Colour(0xffe88a2e) },
            hpf { "HPF", juce::Colour(0xffe8c234) }, vcf { "VCF", juce::Colour(0xff5fb85a) },
            vca { "VCA", juce::Colour(0xff3fa7b0) }, env { "ENV", juce::Colour(0xff4c7fd0) },
            chorus { "CHORUS", juce::Colour(0xff9a6ad0) }, bender { "BENDER", juce::Colour(0xff8a8f96) },
            perform { "PERFORMANCE", juce::Colour(0xff8a8f96) }, patches { "PATCH", juce::Colour(0xff8a8f96) },
            extra { "ADDITIONS", juce::Colour(0xffa06ad8) };

    std::vector<std::unique_ptr<Fader>> faders;
    std::vector<std::unique_ptr<Choice>> choices;

    // the patch section
    juce::TextButton groupButtons[2], bankButtons[8], numberButtons[8];
    juce::TextButton loadButton { "LOAD .SYX" }, saveButton { "SAVE .SYX" }, writeButton { "WRITE" }, holdButton { "HOLD" };
    juce::TextEditor nameEditor;
    juce::HyperlinkButton link;
    std::unique_ptr<juce::FileChooser> chooser;
    int seenChanges = -1;

    juce::MidiKeyboardComponent keyboard;
};

class Mz106Editor final : public juce::AudioProcessorEditor
{
public:
    explicit Mz106Editor(Mz106Processor&);
    void resized() override;

private:
    Panel panel;
};
