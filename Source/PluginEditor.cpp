// Mz106 - Created by Simon Moscrop
// Free software under the GNU AGPL v3; see LICENSE.

#include "PluginEditor.h"

// ---------------------------------------------------------------------------------- look

const juce::Colour Look::panel    (0xff1d1e20);
const juce::Colour Look::strip    (0xff27292c);
const juce::Colour Look::legend   (0xffe9e7e0);
const juce::Colour Look::dim      (0xff8d9196);
const juce::Colour Look::led      (0xffff3b2f);
const juce::Colour Look::addition (0xffa06ad8);
const juce::Colour Look::lcd      (0xff2b1210);
const juce::Colour Look::lcdText  (0xffff5a3c);

Look::Look()
{
    setColour(juce::TextEditor::backgroundColourId, lcd);
    setColour(juce::TextEditor::textColourId, lcdText);
    setColour(juce::TextEditor::outlineColourId, juce::Colours::black);
    setColour(juce::TextEditor::focusedOutlineColourId, lcdText);
    setColour(juce::PopupMenu::backgroundColourId, strip);
    setColour(juce::PopupMenu::textColourId, legend);
    setColour(juce::PopupMenu::highlightedBackgroundColourId, led.withAlpha(0.35f));
    setColour(juce::TooltipWindow::backgroundColourId, strip.brighter(0.1f));
    setColour(juce::TooltipWindow::textColourId, legend);
    setColour(juce::HyperlinkButton::textColourId, juce::Colour(0xff6fb6ff));
}

// A slider as the 106 has them: a slot, and a square black cap with a line across it.
void Look::drawLinearSlider(juce::Graphics& g, int x, int y, int w, int h, float pos, float, float,
                            juce::Slider::SliderStyle, juce::Slider& s)
{
    const float cx = x + w * 0.5f;
    g.setColour(juce::Colours::black);
    g.fillRoundedRectangle(cx - 2.5f, (float) y, 5.0f, (float) h, 2.0f);

    // a scale: eleven ticks, 0 to 10
    g.setColour(dim.withAlpha(0.6f));
    for (int t = 0; t <= 10; ++t)
    {
        const float ty = y + 7.0f + (h - 14.0f) * (1.0f - t / 10.0f);
        g.drawHorizontalLine((int) ty, cx - 12.0f, cx - 6.0f);
        g.drawHorizontalLine((int) ty, cx + 6.0f, cx + 12.0f);
    }

    const auto cap = juce::Rectangle<float>(22.0f, 14.0f).withCentre({ cx, pos });
    g.setColour(juce::Colour(0xff101112));
    g.fillRoundedRectangle(cap, 2.0f);
    g.setColour(s.findColour(juce::Slider::thumbColourId));
    g.fillRect(cap.getX() + 2.0f, cap.getCentreY() - 1.0f, cap.getWidth() - 4.0f, 2.0f);
}

void Look::drawButtonBackground(juce::Graphics& g, juce::Button& b, const juce::Colour&, bool hi, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced(1.0f);
    g.setColour(down ? juce::Colour(0xff4a4d52) : hi ? juce::Colour(0xff3c3f43) : juce::Colour(0xff313337));
    g.fillRoundedRectangle(r, 3.0f);
    g.setColour(juce::Colours::black);
    g.drawRoundedRectangle(r, 3.0f, 1.0f);

    // the LED: lit when the button's position is the switch's
    if (b.getClickingTogglesState() || b.getProperties().contains("led"))
    {
        const bool on = b.getToggleState();
        const auto dot = juce::Rectangle<float>(6.0f, 6.0f).withCentre({ r.getCentreX(), r.getY() + 6.0f });
        g.setColour(on ? led : led.withAlpha(0.15f));
        g.fillEllipse(dot);
    }
}

void Look::drawButtonText(juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    const bool withLed = b.getProperties().contains("led");
    auto r = b.getLocalBounds().reduced(2);
    if (withLed) r.removeFromTop(9);
    g.setColour(legend);
    g.setFont(juce::FontOptions(11.0f, juce::Font::bold));
    g.drawFittedText(b.getButtonText(), r, juce::Justification::centred, 1, 0.6f);
}

// --------------------------------------------------------------------------------- fader

Fader::Fader(Mz106Processor& p, const char* id, const juce::String& l, const juce::String& tip, juce::Colour cap)
    : legend(l)
{
    slider.setSliderStyle(juce::Slider::LinearVertical);
    slider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    slider.setColour(juce::Slider::thumbColourId, cap);
    slider.setTooltip(tip);
    slider.setPopupDisplayEnabled(true, true, nullptr);
    addAndMakeVisible(slider);
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.state, id, slider);
    if (auto* param = p.state.getParameter(id))
        slider.setDoubleClickReturnValue(true, param->convertFrom0to1(param->getDefaultValue()));
}

void Fader::paint(juce::Graphics& g)
{
    g.setColour(Look::legend);
    g.setFont(juce::FontOptions(10.5f, juce::Font::bold));
    g.drawFittedText(legend, getLocalBounds().removeFromBottom(16), juce::Justification::centred, 1, 0.6f);
}

void Fader::resized()
{
    slider.setBounds(getLocalBounds().withTrimmedBottom(18));
}

// -------------------------------------------------------------------------------- choice

Choice::Choice(Mz106Processor& p, const char* id, juce::StringArray labels, std::vector<int> pos,
               const juce::String& l, const juce::String& tip, bool off, bool vert)
    : param(p.state.getParameter(id)), positions(std::move(pos)), legend(l), canBeOff(off), vertical(vert)
{
    for (int i = 0; i < labels.size(); ++i)
    {
        auto b = std::make_unique<juce::TextButton>(labels[i]);
        b->getProperties().set("led", true);
        b->setTooltip(tip);
        const int position = positions[(size_t) i];
        b->onClick = [this, position]
        {
            if (param == nullptr) return;
            const int now = juce::roundToInt(param->convertFrom0to1(param->getValue()));
            const int to = canBeOff && now == position ? 0 : position;
            param->beginChangeGesture();
            param->setValueNotifyingHost(param->convertTo0to1((float) to));
            param->endChangeGesture();
        };
        addAndMakeVisible(*b);
        buttons.push_back(std::move(b));
    }
    timerCallback();
    startTimerHz(15);
}

void Choice::timerCallback()
{
    if (param == nullptr) return;
    const int now = juce::roundToInt(param->convertFrom0to1(param->getValue()));
    for (size_t i = 0; i < buttons.size(); ++i)
        buttons[i]->setToggleState(positions[i] == now, juce::dontSendNotification);
}

void Choice::paint(juce::Graphics& g)
{
    g.setColour(Look::legend);
    g.setFont(juce::FontOptions(10.5f, juce::Font::bold));
    g.drawFittedText(legend, getLocalBounds().removeFromBottom(16), juce::Justification::centred, 1, 0.6f);
}

void Choice::resized()
{
    // stacked from the top, or side by side, each a button's height
    const auto r = getLocalBounds().withTrimmedBottom(18);
    const int n = (int) buttons.size();
    const int w = vertical ? r.getWidth() - 2 : r.getWidth() / juce::jmax(1, n) - 4;
    for (int i = 0; i < n; ++i)
        buttons[(size_t) i]->setBounds(vertical ? r.getX() + 1 : r.getX() + i * (w + 4),
                                       vertical ? r.getY() + i * 40 : r.getY(), w, 36);
}

// ------------------------------------------------------------------------------- section

void Section::paint(juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour(Look::strip);
    g.fillRoundedRectangle(r, 4.0f);
    g.setColour(colour);
    g.fillRoundedRectangle(r.removeFromTop(18.0f), 4.0f);
    g.setColour(juce::Colours::black.withAlpha(0.85f));
    g.setFont(juce::FontOptions(12.0f, juce::Font::bold));
    g.drawText(title, getLocalBounds().removeFromTop(18).withTrimmedLeft(8), juce::Justification::centredLeft);
}

// --------------------------------------------------------------------------------- panel

Fader& Panel::fader(Section& s, const char* id, const char* legend, const char* tip, juce::Colour cap)
{
    faders.push_back(std::make_unique<Fader>(processor, id, legend, tip, cap));
    s.addAndMakeVisible(*faders.back());
    return *faders.back();
}

Choice& Panel::choice(Section& s, const char* id, juce::StringArray labels, std::vector<int> positions,
                      const char* legend, const char* tip, bool canBeOff, bool vertical)
{
    choices.push_back(std::make_unique<Choice>(processor, id, labels, std::move(positions), legend, tip, canBeOff, vertical));
    s.addAndMakeVisible(*choices.back());
    return *choices.back();
}

Panel::Panel(Mz106Processor& p)
    : processor(p), keyboard(p.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard)
{
    setLookAndFeel(&look);

    for (auto* s : { &lfo, &dco, &hpf, &vcf, &vca, &env, &chorus, &bender, &perform, &patches, &extra })
        addAndMakeVisible(s);

    fader(lfo, "lfoRate", "RATE", "LFO rate: 0.1 Hz to 30 Hz. One triangle LFO, shared by all six voices.");
    fader(lfo, "lfoDelay", "DELAY", "How long the LFO waits after a key, then fades in - up to three seconds.");

    choice(dco, "range", { "16'", "8'", "4'" }, { 0, 1, 2 }, "RANGE", "The DCO's octave.", false, true);
    fader(dco, "dcoLfo", "LFO", "Vibrato: how far the LFO moves the pitch.");
    fader(dco, "pwm", "PWM", "Pulse width: from a square at 0 to a thin pulse at 10 - set here, or swept by the LFO.");
    choice(dco, "pwmMode", { "LFO", "MAN" }, { 0, 1 }, "PWM", "What sets the pulse width: the LFO sweeps it, MAN holds it where the PWM slider is.", false, true);
    choice(dco, "pulse", { "PULSE" }, { 1 }, "", "The pulse wave on or off.", true, true);
    choice(dco, "saw", { "SAW" }, { 1 }, "", "The sawtooth on or off.", true, true);
    fader(dco, "sub", "SUB", "The sub oscillator: a square an octave down, locked to the DCO.");
    fader(dco, "noise", "NOISE", "White noise into the filter.");

    fader(hpf, "hpf", "FREQ", "The high-pass filter: 0 boosts the bass, 1 is flat, 2 and 3 thin the bottom out.");

    choice(vcf, "envInvert", { "+", "-" }, { 0, 1 }, "ENV", "The envelope opens the filter (+), or closes it (-).", false, true);
    fader(vcf, "cutoff", "FREQ", "Filter cutoff - the 80017A's 24 dB/octave lowpass.");
    fader(vcf, "res", "RES", "Resonance. Toward the top it whistles; the bass thins as it rises, as on the 106.");
    fader(vcf, "vcfEnv", "ENV", "How far the envelope moves the cutoff.");
    fader(vcf, "vcfLfo", "LFO", "How far the LFO moves the cutoff.");
    fader(vcf, "kybd", "KYBD", "How much the cutoff follows the keyboard.");

    choice(vca, "vcaMode", { "ENV", "GATE" }, { 0, 1 }, "MODE", "The VCA follows the envelope, or simply opens while a key is held.", false, true);
    fader(vca, "level", "LEVEL", "The voices' level.");

    fader(env, "attack", "A", "Attack: 1.5 ms to 3 s.");
    fader(env, "decay", "D", "Decay: 1.5 ms to 12 s.");
    fader(env, "sustain", "S", "Sustain level.");
    fader(env, "release", "R", "Release: 1.5 ms to 12 s.");

    choice(chorus, "chorus", { "I", "II" }, { 1, 2 }, "CHORUS", "The stereo chorus: I slow, II faster. Press the lit one to switch it off.", true, true);

    fader(bender, "bendDco", "DCO", "How far the bender bends the pitch, up to an octave.");
    fader(bender, "bendVcf", "VCF", "How far the bender moves the cutoff.");
    fader(bender, "bendLfo", "LFO", "How much LFO pushing the bender away (the mod wheel) adds.");

    choice(perform, "poly", { "POLY 1", "POLY 2" }, { 0, 1 }, "KEY ASSIGN",
           "POLY 1: each note takes the next voice round, releases ringing on. POLY 2: a repeated note takes its voice back.", false, true);
    fader(perform, "transpose", "TRANSPOSE", "Transpose the keyboard, a semitone a step.");
    holdButton.getProperties().set("led", true);
    holdButton.setClickingTogglesState(true);
    holdButton.setTooltip("HOLD: notes sound on after their keys are let go, until HOLD is released. A sustain pedal does the same.");
    holdButton.onClick = [this] { processor.holdButton(holdButton.getToggleState()); };
    perform.addAndMakeVisible(holdButton);

    fader(extra, "hiss", "HISS", "Not on the 106: how much of the chorus's hiss to keep. 100% is the machine's.", Look::addition);
    fader(extra, "spread", "SPREAD", "Not on the 106: how different the six voices are. 100% is like a real one; 0 makes them identical.", Look::addition);
    fader(extra, "volume", "VOLUME", "Output volume.", Look::addition);

    // the patch section: GROUP, BANK and NUMBER, as on the 106
    for (int gIdx = 0; gIdx < 2; ++gIdx)
    {
        auto& b = groupButtons[gIdx];
        b.setButtonText(gIdx == 0 ? "A" : "B");
        b.getProperties().set("led", true);
        b.onClick = [this, gIdx] { const int prog = processor.getCurrentProgram(); choose(gIdx, (prog % 64) / 8, prog % 8); };
        patches.addAndMakeVisible(b);
    }
    for (int i = 0; i < 8; ++i)
    {
        bankButtons[i].setButtonText(juce::String(i + 1));
        bankButtons[i].getProperties().set("led", true);
        bankButtons[i].onClick = [this, i] { const int prog = processor.getCurrentProgram(); choose(prog / 64, i, prog % 8); };
        patches.addAndMakeVisible(bankButtons[i]);

        numberButtons[i].setButtonText(juce::String(i + 1));
        numberButtons[i].getProperties().set("led", true);
        numberButtons[i].onClick = [this, i] { const int prog = processor.getCurrentProgram(); choose(prog / 64, (prog % 64) / 8, i); };
        patches.addAndMakeVisible(numberButtons[i]);
    }
    for (auto* b : { &loadButton, &saveButton, &writeButton })
        patches.addAndMakeVisible(*b);
    loadButton.setTooltip("Load Juno-106 patches from a .syx: a whole bank of dumps, or a single patch onto the panel.");
    saveButton.setTooltip("Save the memory, or the panel's patch, as a .syx a real Juno-106 will load.");
    writeButton.setTooltip("WRITE the panel into a memory slot.");
    loadButton.onClick = [this] { loadMenu(); };
    saveButton.onClick = [this] { saveMenu(); };
    writeButton.onClick = [this] { writeMenu(); };

    nameEditor.setFont(juce::FontOptions(18.0f, juce::Font::bold));
    nameEditor.setJustification(juce::Justification::centredLeft);
    nameEditor.setInputRestrictions(16);
    nameEditor.setTooltip("The patch's name. A 106 keeps none - it lives here, and in your project.");
    nameEditor.onTextChange = [this] { processor.setPatchName(nameEditor.getText().toUpperCase()); };
    patches.addAndMakeVisible(nameEditor);

    link.setButtonText("github.com/simozzer/Mz106  v" JucePlugin_VersionString);
    link.setURL(juce::URL("https://github.com/simozzer/Mz106"));
    link.setFont(juce::FontOptions(13.0f, juce::Font::underlined), false, juce::Justification::centredRight);
    addAndMakeVisible(link);

    keyboard.setAvailableRange(24, 108);
    keyboard.setLowestVisibleKey(36);
    keyboard.setKeyWidth(26.0f);
    addAndMakeVisible(keyboard);

    timerCallback();
    startTimerHz(15);
}

Panel::~Panel()
{
    stopTimer();
    setLookAndFeel(nullptr);
}

void Panel::choose(int group, int bank, int number)
{
    processor.setCurrentProgram(group * 64 + bank * 8 + number);
}

void Panel::timerCallback()
{
    const int prog = processor.getCurrentProgram();
    for (int gIdx = 0; gIdx < 2; ++gIdx) groupButtons[gIdx].setToggleState(prog / 64 == gIdx, juce::dontSendNotification);
    for (int i = 0; i < 8; ++i)
    {
        bankButtons[i].setToggleState((prog % 64) / 8 == i, juce::dontSendNotification);
        numberButtons[i].setToggleState(prog % 8 == i, juce::dontSendNotification);
    }
    holdButton.setToggleState(processor.holding(), juce::dontSendNotification);

    if (processor.changeCount() != seenChanges)
    {
        seenChanges = processor.changeCount();
        if (! nameEditor.hasKeyboardFocus(true)) nameEditor.setText(processor.patchName(), false);
        repaint();
    }
}

void Panel::loadMenu()
{
    juce::PopupMenu m;
    m.addItem(1, "Load a .syx of Juno-106 patches...");
    m.addItem(2, "Restore the factory patches");
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&loadButton), [this] (int c)
    {
        if (c == 2) { processor.factoryReset(); return; }
        if (c != 1) return;
        chooser = std::make_unique<juce::FileChooser>("Open Juno-106 patches", juce::File(), "*.syx;*.SYX;*.bin");
        chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                             [this] (const juce::FileChooser& fc)
        {
            const auto file = fc.getResult();
            if (file == juce::File()) return;
            juce::String message;
            const bool ok = processor.loadSyx(file, message);
            juce::NativeMessageBox::showMessageBoxAsync(ok ? juce::MessageBoxIconType::InfoIcon : juce::MessageBoxIconType::WarningIcon,
                                                        ok ? "Loaded" : "Could not load that file", message, this);
        });
    });
}

void Panel::saveMenu()
{
    juce::PopupMenu m;
    m.addItem(1, "Save all 128 patches...");
    m.addItem(2, "Save this patch...");
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&saveButton), [this] (int c)
    {
        if (c == 0) return;
        const bool all = c == 1;
        const auto suggested = (all ? processor.bankName() : processor.patchName()).replaceCharacters(" &/\\:", "_____") + ".syx";
        chooser = std::make_unique<juce::FileChooser>(all ? "Save the patches" : "Save the patch",
                                                      juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile(suggested), "*.syx");
        chooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
                             [this, all] (const juce::FileChooser& fc)
        {
            auto file = fc.getResult();
            if (file == juce::File()) return;
            if (! file.hasFileExtension("syx")) file = file.withFileExtension("syx");
            if (! (all ? processor.saveBank(file) : processor.savePatch(file)))
                juce::NativeMessageBox::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Could not save",
                                                            "Could not write " + file.getFullPathName(), this);
        });
    });
}

void Panel::writeMenu()
{
    juce::PopupMenu m;
    for (int group = 0; group < 2; ++group)
        for (int bank = 0; bank < 8; ++bank)
        {
            juce::PopupMenu sub;
            for (int n = 0; n < 8; ++n)
            {
                const int slot = group * 64 + bank * 8 + n;
                sub.addItem(slot + 1, processor.getProgramName(slot), true, slot == processor.getCurrentProgram());
            }
            m.addSubMenu(juce::String(group == 0 ? "A" : "B") + juce::String(bank + 1), sub);
        }
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&writeButton), [this] (int c)
    {
        if (c > 0) processor.writeTo(c - 1);
    });
}

void Panel::paint(juce::Graphics& g)
{
    g.fillAll(Look::panel);

    g.setColour(Look::legend);
    g.setFont(juce::FontOptions(36.0f, juce::Font::bold));
    g.drawText("Mz106", 16, 8, 140, 44, juce::Justification::left);
    g.setColour(Look::dim);
    g.setFont(juce::FontOptions(11.0f, juce::Font::bold));
    g.drawText("POLYPHONIC SYNTHESIZER", 150, 16, 220, 14, juce::Justification::left);
    g.drawText("6 VOICES  DCO  80017A VCF  STEREO CHORUS", 150, 31, 300, 14, juce::Justification::left);

}

void Panel::paintOverChildren(juce::Graphics& g)
{
    // the patch's number on its LED display, as the 106 shows it - over the PATCH section
    const int prog = processor.getCurrentProgram();
    const auto lcdArea = juce::Rectangle<int>(patches.getX() + 10, patches.getY() + 30, 84, 40);
    g.setColour(Look::lcd);
    g.fillRoundedRectangle(lcdArea.toFloat(), 3.0f);
    g.setColour(Look::lcdText);
    g.setFont(juce::FontOptions(28.0f, juce::Font::bold));
    g.drawText(juce::String(j106::Bank::number(prog)), lcdArea, juce::Justification::centred);
}

void Panel::resized()
{
    link.setBounds(getWidth() - 330, 16, 314, 24);

    auto place = [] (Section& s, int x, int y, int w, int h) { s.setBounds(x, y, w, h); };
    const int top = 64, rowH = 300;
    place(lfo, 12, top, 130, rowH);
    place(dco, 148, top, 430, rowH);
    place(hpf, 584, top, 70, rowH);
    place(vcf, 660, top, 340, rowH);
    place(vca, 1006, top, 120, rowH);
    place(env, 1132, top, 256, rowH);

    const int low = top + rowH + 8, lowH = 168;
    place(bender, 12, low, 190, lowH);
    place(perform, 208, low, 250, lowH);
    place(chorus, 464, low, 110, lowH);
    place(patches, 580, low, 560, lowH);
    place(extra, 1146, low, 242, lowH);

    keyboard.setBounds(12, low + lowH + 8, getWidth() - 24, getHeight() - (low + lowH + 8) - 12);

    // the sections' own contents, left to right
    auto lay = [] (Section& s, std::initializer_list<std::pair<juce::Component*, int>> items)
    {
        auto r = s.inner();
        for (auto [c, w] : items) { c->setBounds(r.removeFromLeft(w)); r.removeFromLeft(4); }
    };

    auto F = [this] (size_t i) -> juce::Component* { return faders[i].get(); };
    auto C = [this] (size_t i) -> juce::Component* { return choices[i].get(); };

    // faders in the order they were made: lfo 0-1, dco 2-5, hpf 6, vcf 7-11, vca 12, env 13-16,
    // bender 17-19, transpose 20, additions 21-23; choices: range 0, pwm mode 1, pulse 2, saw 3,
    // env polarity 4, vca mode 5, chorus 6, poly 7
    lay(lfo, { { F(0), 54 }, { F(1), 54 } });
    lay(dco, { { C(0), 50 }, { F(2), 50 }, { F(3), 50 }, { C(1), 50 }, { C(2), 50 }, { C(3), 50 }, { F(4), 50 }, { F(5), 50 } });
    lay(hpf, { { F(6), 54 } });
    lay(vcf, { { C(4), 50 }, { F(7), 52 }, { F(8), 52 }, { F(9), 52 }, { F(10), 52 }, { F(11), 52 } });
    lay(vca, { { C(5), 50 }, { F(12), 52 } });
    lay(env, { { F(13), 56 }, { F(14), 56 }, { F(15), 56 }, { F(16), 56 } });
    lay(chorus, { { C(6), 90 } });
    lay(bender, { { F(17), 54 }, { F(18), 54 }, { F(19), 54 } });
    lay(extra, { { F(21), 70 }, { F(22), 70 }, { F(23), 70 } });
    {
        auto r = perform.inner();
        C(7)->setBounds(r.removeFromLeft(80));
        r.removeFromLeft(8);
        F(20)->setBounds(r.removeFromLeft(70));
        r.removeFromLeft(8);
        holdButton.setBounds(r.removeFromTop(48).withWidth(60));
    }
    {
        auto r = patches.inner();
        auto left = r.removeFromLeft(96);
        left.removeFromTop(48);                   // the LED display, painted by the panel
        groupButtons[0].setBounds(left.removeFromTop(36).removeFromLeft(46));
        groupButtons[1].setBounds(groupButtons[0].getBounds().translated(48, 0));
        r.removeFromLeft(6);
        nameEditor.setBounds(r.removeFromTop(30).withTrimmedRight(260));
        auto actions = juce::Rectangle<int>(nameEditor.getRight() + 6, nameEditor.getY(), 250, 30);
        loadButton.setBounds(actions.removeFromLeft(82));
        saveButton.setBounds(actions.removeFromLeft(82).translated(2, 0));
        writeButton.setBounds(actions.removeFromLeft(80).translated(4, 0));
        r.removeFromTop(6);
        auto banks = r.removeFromTop(40), numbers = r.removeFromTop(40);
        const int w = banks.getWidth() / 8;
        for (int i = 0; i < 8; ++i)
        {
            bankButtons[i].setBounds(banks.getX() + i * w, banks.getY(), w - 3, 38);
            numberButtons[i].setBounds(numbers.getX() + i * w, numbers.getY() + 2, w - 3, 38);
        }
    }
}

// -------------------------------------------------------------------------------- editor

Mz106Editor::Mz106Editor(Mz106Processor& p) : AudioProcessorEditor(p), panel(p)
{
    addAndMakeVisible(panel);
    setResizable(true, true);
    getConstrainer()->setFixedAspectRatio((double) Panel::designWidth / Panel::designHeight);
    setResizeLimits(Panel::designWidth / 2, Panel::designHeight / 2, Panel::designWidth * 2, Panel::designHeight * 2);
    setSize(1190, 629);
}

void Mz106Editor::resized()
{
    const float scale = (float) getWidth() / (float) Panel::designWidth;
    panel.setBounds(0, 0, Panel::designWidth, Panel::designHeight);
    panel.setTransform(juce::AffineTransform::scale(scale));
}
