// Mz106 - Created by Simon Moscrop
// Free software under the GNU AGPL v3; see LICENSE.

#include "PluginProcessor.h"

#include "J106/Banks.h"
#include "PluginEditor.h"

Mz106Processor::Mz106Processor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      state(*this, nullptr, "Mz106", params::createLayout()),
      reader(state)
{
    factoryReset();
}

Mz106Processor::~Mz106Processor()
{
    cancelPendingUpdate();
}

void Mz106Processor::prepareToPlay(double sampleRate, int)
{
    engine.prepare(sampleRate);
    engine.setSettings(reader.read());
    keyboardState.reset();
}

bool Mz106Processor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
}

void Mz106Processor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    keyboardState.processNextMidiBuffer(midi, 0, n, true);

    engine.setSettings(reader.read());

    // HOLD: the panel's button, or a pedal - either holds
    if (const int h = holdWanted.exchange(-1); h >= 0)
    {
        holdOn = h == 1;
        engine.hold(holdOn.load() || pedal.load());
    }

    buffer.clear();
    if (buffer.getNumChannels() == 0) return;

    float* left = buffer.getWritePointer(0);
    float* right = buffer.getNumChannels() > 1 ? buffer.getWritePointer(1) : nullptr;
    int pos = 0;

    for (const auto meta : midi)
    {
        const int at = juce::jlimit(0, n, meta.samplePosition);
        if (at > pos)
        {
            engine.render(left + pos, right != nullptr ? right + pos : nullptr, at - pos);
            pos = at;
        }
        handle(meta.getMessage());
    }
    if (pos < n) engine.render(left + pos, right != nullptr ? right + pos : nullptr, n - pos);
}

void Mz106Processor::handle(const juce::MidiMessage& m)
{
    if (m.isNoteOn())
        engine.noteOn(m.getNoteNumber());
    else if (m.isNoteOff())
        engine.noteOff(m.getNoteNumber());
    else if (m.isPitchWheel())
        engine.bend((float) (m.getPitchWheelValue() - 8192) / 8192.0f);
    else if (m.isControllerOfType(1))
        engine.modLever((float) m.getControllerValue() / 127.0f);
    else if (m.isControllerOfType(64))
    {
        pedal = m.getControllerValue() >= 64;
        engine.hold(holdOn.load() || pedal.load());
    }
    else if (m.isAllNotesOff())
        engine.allNotesOff();
    else if (m.isAllSoundOff())
        engine.allSoundOff();
    else if (m.isProgramChange())
    {
        pendingProgram = m.getProgramChangeNumber();
        triggerAsyncUpdate();
    }
    else if (m.isSysEx())
    {
        // the 106's own messages: a patch dump (30) or a slider or switch moved (32)
        const auto* d = m.getSysExData();
        const int size = m.getSysExDataSize();
        if (size >= 4 && d[0] == 0x41 && (d[1] == 0x30 || d[1] == 0x32))
        {
            std::unique_lock<std::mutex> lock(sysexLock, std::try_to_lock);
            if (lock.owns_lock() && pendingSysex.size() < 256)
            {
                std::vector<uint8_t> msg { 0xF0 };
                msg.insert(msg.end(), d, d + size);
                msg.push_back(0xF7);
                pendingSysex.push_back(std::move(msg));
                triggerAsyncUpdate();
            }
        }
    }
}

void Mz106Processor::handleAsyncUpdate()
{
    if (const int p = pendingProgram.exchange(-1); p >= 0) setCurrentProgram(p);

    std::vector<std::vector<uint8_t>> messages;
    {
        std::lock_guard<std::mutex> lock(sysexLock);
        messages.swap(pendingSysex);
    }

    for (const auto& msg : messages)
    {
        j106::Settings s = reader.read();
        if (msg[2] == 0x32 && msg.size() >= 7)
            j106::applyParameter(s, msg[4], msg[5]);
        else if (msg[2] == 0x30 && msg.size() >= 23)
        {
            j106::Bank b;
            int count = 0;
            std::string error;
            if (! j106::readSysex(msg.data(), msg.size(), b, count, error)) continue;
            b.patches[msg[4] & 127].applyTo(s);
        }
        params::write(s, state);
    }
}

// ------------------------------------------------------------------------------- memory

void Mz106Processor::choose(int index)
{
    program = juce::jlimit(0, 127, index);
    j106::Settings s = reader.read();
    memory.patches[(size_t) program].applyTo(s);
    params::write(s, state);
    name = juce::String(memory.patches[(size_t) program].name);
    ++changes;
}

void Mz106Processor::setCurrentProgram(int index)
{
    choose(index);
    updateHostDisplay(ChangeDetails().withProgramChanged(true));
}

const juce::String Mz106Processor::getProgramName(int index)
{
    if (index < 0 || index > 127) return {};
    return juce::String(j106::Bank::number(index)) + " " + juce::String(memory.patches[(size_t) index].name);
}

void Mz106Processor::factoryReset()
{
    memory = j106::factoryBank();
    memoryName = "FACTORY";
    choose(0);
    updateHostDisplay(ChangeDetails().withProgramChanged(true).withParameterInfoChanged(true));
}

bool Mz106Processor::loadSyx(const juce::File& file, juce::String& message)
{
    juce::MemoryBlock data;
    if (! file.loadFileAsData(data)) { message = "could not read " + file.getFileName(); return false; }

    j106::Bank b = memory;
    int count = 0;
    std::string error;
    if (! j106::readSysex(static_cast<const uint8_t*>(data.getData()), data.getSize(), b, count, error))
    {
        message = juce::String(error);
        return false;
    }

    // name what came in after the file, as the 106 itself names nothing
    for (auto& p : b.patches)
        if (p.name.rfind("PATCH ", 0) == 0) p.name = file.getFileNameWithoutExtension().toUpperCase().substring(0, 10).toStdString() + " " + p.name.substr(6);

    if (count == 1)
    {
        // one patch: onto the panel, the memory untouched. Read again into an empty bank, the
        // one slot it fills is the patch.
        j106::Bank fresh;
        j106::readSysex(static_cast<const uint8_t*>(data.getData()), data.getSize(), fresh, count, error);
        j106::Settings s = reader.read();
        for (const auto& p : fresh.patches)
            if (! p.name.empty()) { p.applyTo(s); break; }
        params::write(s, state);
        message = "one patch, now on the panel - WRITE it to keep it";
        return true;
    }

    memory = b;
    memoryName = file.getFileNameWithoutExtension().toUpperCase();
    choose(0);
    updateHostDisplay(ChangeDetails().withProgramChanged(true));
    message = juce::String(count) + " patches";
    return true;
}

bool Mz106Processor::saveBank(const juce::File& file) const
{
    const auto s = j106::bankSysex(memory);
    return file.replaceWithData(s.data(), s.size());
}

bool Mz106Processor::savePatch(const juce::File& file) const
{
    const auto p = j106::Patch::from(reader.read(), name.toStdString());
    const auto s = j106::patchSysex(p, program);
    return file.replaceWithData(s.data(), s.size());
}

void Mz106Processor::writeTo(int slot)
{
    slot = juce::jlimit(0, 127, slot);
    memory.patches[(size_t) slot] = j106::Patch::from(reader.read(), name.toStdString());
    program = slot;
    updateHostDisplay(ChangeDetails().withProgramChanged(true));
    ++changes;
}

void Mz106Processor::setPatchName(const juce::String& n)
{
    name = n.substring(0, 16);
    ++changes;
}

// -------------------------------------------------------------------------------- state

void Mz106Processor::getStateInformation(juce::MemoryBlock& destData)
{
    auto copy = state.copyState();
    const auto s = j106::bankSysex(memory);
    copy.setProperty("bank", juce::Base64::toBase64(s.data(), s.size()), nullptr);

    juce::StringArray names;
    for (const auto& p : memory.patches) names.add(juce::String(p.name));
    copy.setProperty("names", names.joinIntoString("|"), nullptr);
    copy.setProperty("bankName", memoryName, nullptr);
    copy.setProperty("program", program, nullptr);
    copy.setProperty("patchName", name, nullptr);

    if (auto xml = copy.createXml())
        copyXmlToBinary(*xml, destData);
}

void Mz106Processor::setStateInformation(const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary(data, sizeInBytes);
    if (xml == nullptr || ! xml->hasTagName(state.state.getType())) return;
    auto tree = juce::ValueTree::fromXml(*xml);

    juce::MemoryOutputStream bytes;
    if (juce::Base64::convertFromBase64(bytes, tree.getProperty("bank").toString()))
    {
        j106::Bank b;
        int count = 0;
        std::string error;
        if (j106::readSysex(static_cast<const uint8_t*>(bytes.getData()), bytes.getDataSize(), b, count, error) && count == 128)
        {
            const auto names = juce::StringArray::fromTokens(tree.getProperty("names").toString(), "|", "");
            for (int i = 0; i < 128 && i < names.size(); ++i) b.patches[(size_t) i].name = names[i].toStdString();
            memory = b;
        }
    }
    memoryName = tree.getProperty("bankName", memoryName).toString();
    program = juce::jlimit(0, 127, (int) tree.getProperty("program", 0));
    name = tree.getProperty("patchName", juce::String(memory.patches[(size_t) program].name)).toString();

    state.replaceState(tree);
    ++changes;
    updateHostDisplay(ChangeDetails().withProgramChanged(true));
}

juce::AudioProcessorEditor* Mz106Processor::createEditor()
{
    return new Mz106Editor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new Mz106Processor();
}
