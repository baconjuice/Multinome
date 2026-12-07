#pragma once

// MIDI outputs by name, opened when first used. "Multinome" is the app's own
// virtual output (macOS and Linux), so a DAW can record or play from it.

#include <juce_audio_devices/juce_audio_devices.h>

#include <map>
#include <memory>

namespace mn
{
class MidiPorts
{
public:
    MidiPorts();

    // The virtual port's real name. Test runs use another, so they don't clash
    // with a Multinome that is already running. Pages still say "Multinome".
    static inline juce::String virtualName { "Multinome" };

    // Names for the port menus: the virtual port first (when there is one), then the hardware/IAC outputs.
    juce::StringArray outputNames() const;
    static juce::StringArray inputNames();

    void send (const juce::String& port, const uint8_t* bytes, int size);   // any thread
    void refresh();   // forget opened outputs so unplugged/replugged devices reopen

private:
    juce::MidiOutput* get (const juce::String& name);

    juce::CriticalSection lock;
    std::unique_ptr<juce::MidiOutput> virtualOut;
    std::map<juce::String, std::unique_ptr<juce::MidiOutput>> outs;
    std::map<juce::String, bool> failed;
};
} // namespace mn
