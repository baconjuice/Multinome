#pragma once

// Optional OSC remote control and note output, for other apps (TouchOSC,
// Max, Pure Data, a Raspberry Pi synth...).
//
// In (listen port, default 8000):
//   /multinome/play   /multinome/stop   /multinome/reset
//   /multinome/bpm f  /multinome/page i (0-based)
// Out (send host:port, default 127.0.0.1:9000):
//   /multinome/note page note velocity   (velocity 0 = note off)

#include <juce_osc/juce_osc.h>

#include <functional>

namespace mn
{
class OscBridge : private juce::OSCReceiver::Listener<juce::OSCReceiver::MessageLoopCallback>
{
public:
    struct Settings
    {
        bool enabled = false;
        int listenPort = 8000;
        juce::String sendHost = "127.0.0.1";
        int sendPort = 9000;
    };

    OscBridge();
    ~OscBridge() override;

    // Returns an error message, empty on success.
    juce::String apply (const Settings&);
    const Settings& getSettings() const { return settings; }

    void note (int page, int note, int velocity);   // engine thread

    std::function<void()> onPlay, onStop, onReset;
    std::function<void (double)> onBpm;
    std::function<void (int)> onPage;

    juce::var toVar() const;
    static Settings fromVar (const juce::var&);

private:
    void oscMessageReceived (const juce::OSCMessage&) override;

    Settings settings;
    juce::OSCReceiver receiver;
    juce::OSCSender sender;
    std::atomic<bool> sending { false };
    juce::CriticalSection sendLock;   // note() runs on the engine thread
};
} // namespace mn
