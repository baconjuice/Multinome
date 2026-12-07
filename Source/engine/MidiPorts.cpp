#include "engine/MidiPorts.h"

#include "core/Session.h"

namespace mn
{
MidiPorts::MidiPorts()
{
#if JUCE_MAC || JUCE_LINUX || JUCE_BSD
    virtualOut = juce::MidiOutput::createNewDevice (virtualName);
#endif
}

juce::StringArray MidiPorts::outputNames() const
{
    juce::StringArray names;
    if (virtualOut != nullptr)
        names.add (kDefaultPort);
    for (auto& d : juce::MidiOutput::getAvailableDevices())
        if (d.name != kDefaultPort && d.name != virtualName)
            names.addIfNotAlreadyThere (d.name);
    return names;
}

juce::StringArray MidiPorts::inputNames()
{
    juce::StringArray names;
    for (auto& d : juce::MidiInput::getAvailableDevices())
        if (d.name != kDefaultPort)
            names.addIfNotAlreadyThere (d.name);
    return names;
}

juce::MidiOutput* MidiPorts::get (const juce::String& name)
{
    if (name == kDefaultPort && virtualOut != nullptr)
        return virtualOut.get();
    if (auto it = outs.find (name); it != outs.end())
        return it->second.get();
    if (failed.count (name) > 0)
        return nullptr;
    for (auto& d : juce::MidiOutput::getAvailableDevices())
        if (d.name == name)
            if (auto o = juce::MidiOutput::openDevice (d.identifier))
                return (outs[name] = std::move (o)).get();
    failed[name] = true;
    return nullptr;
}

void MidiPorts::send (const juce::String& port, const uint8_t* bytes, int size)
{
    const juce::ScopedLock sl (lock);
    if (auto* o = get (port))
        o->sendMessageNow (juce::MidiMessage (bytes, size));
}

void MidiPorts::refresh()
{
    const juce::ScopedLock sl (lock);
    outs.clear();
    failed.clear();
}
} // namespace mn
