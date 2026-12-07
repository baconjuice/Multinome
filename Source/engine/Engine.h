#pragma once

// The sequencer engine: a high-priority thread that runs the 24 ppqn clock
// (internal, or following MIDI clock from an input), plays each 16th through
// playSixteenth() and sends the MIDI at the right moments.
//
// The session is shared with the UI: take `lock` around any read or edit.

#include "core/Sequencer.h"
#include "core/Session.h"
#include "engine/MidiPorts.h"

#include <juce_audio_devices/juce_audio_devices.h>

#include <atomic>
#include <functional>
#include <map>

namespace mn
{
class Engine : private juce::Thread, private juce::MidiInputCallback
{
public:
    Engine();
    ~Engine() override;

    juce::CriticalSection lock;
    Session session;     // guarded by lock
    MidiPorts ports;

    void play();
    void stop();
    void reset();        // back to step 1 (keeps playing if running)
    bool isPlaying() const { return playing.load(); }

    void setClockInput (const juce::String& name);    // MIDI in for Receive mode
    void setClockOutput (const juce::String& name);   // MIDI out for Send mode
    juce::String getClockInput() const { return clockInName; }
    juce::String getClockOutput() const { return clockOutName; }
    double receivedBpm() const { return measuredBpm.load(); }

    // Every note on/off sent, for the OSC bridge (called on the engine thread).
    std::function<void (int page, int note, int velocity)> onNote;

    // Ends all sounding notes now (used when changing ports or channels).
    void flushNotes();

private:
    struct Item
    {
        bool isStep = false;
        int64_t sixteenth = 0;
        double sixteenthMs = 0;
        MidiEvent midi;
    };

    void run() override;
    void handleIncomingMidiMessage (juce::MidiInput*, const juce::MidiMessage&) override;

    void startLocked();
    bool sendingClockLocked() const { return session.clock == ClockMode::Send && clockOutName.isNotEmpty(); }
    void stopLocked();
    void tickLocked (double t, double tickMs);
    void processDueLocked (double now);
    void sendLocked (const MidiEvent&);
    double tickMsLocked() const { return 60000.0 / (session.bpm * 24.0); }

    std::atomic<bool> playing { false };
    std::atomic<double> measuredBpm { 0 };
    int64_t ticks = 0;
    double nextTick = 0;
    bool pendingStart = false;
    double lastExternalTick = 0, externalTickMs = 0;
    std::multimap<double, Item> queue;   // by due time (ms, hi-res counter)

    juce::String clockInName, clockOutName;
    std::unique_ptr<juce::MidiInput> clockIn;
    juce::WaitableEvent wake;
};
} // namespace mn
