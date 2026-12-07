#include "engine/Engine.h"

namespace mn
{
static double nowMs() { return juce::Time::getMillisecondCounterHiRes(); }

Engine::Engine() : juce::Thread ("Multinome clock")
{
    session = Session::makeDefault();
    // Real-time priority keeps the clock tight. Linux only allows it to users
    // with an rtprio limit (see the README), so fall back to high priority.
    if (! startRealtimeThread (juce::Thread::RealtimeOptions{}.withPriority (10)))
        startThread (juce::Thread::Priority::highest);
}

Engine::~Engine()
{
    {
        const juce::ScopedLock sl (lock);
        stopLocked();
    }
    signalThreadShouldExit();
    wake.signal();
    stopThread (2000);
    if (clockIn != nullptr)
        clockIn->stop();
}

// ---------------------------------------------------------------------------
void Engine::play()
{
    const juce::ScopedLock sl (lock);
    if (session.clock == ClockMode::Receive || playing)
        return;
    if (sendingClockLocked())
        pendingStart = true;   // start on the next tick of the running clock, so its spacing never jumps
    else
    {
        startLocked();
        nextTick = nowMs();
    }
    wake.signal();
}

void Engine::stop()
{
    const juce::ScopedLock sl (lock);
    stopLocked();
}

void Engine::reset()
{
    const juce::ScopedLock sl (lock);
    for (auto& p : session.pages)
        p.playhead = 0;
    if (playing)
    {
        // restart from step 1 on the next tick
        for (auto it = queue.begin(); it != queue.end();)
            it = it->second.isStep ? queue.erase (it) : std::next (it);
        ticks = 0;
        if (session.clock == ClockMode::Send && clockOutName.isNotEmpty())
        {
            const uint8_t start = 0xfa;
            ports.send (clockOutName, &start, 1);
        }
    }
    else
        ticks = 0;
}

void Engine::flushNotes()
{
    const juce::ScopedLock sl (lock);
    for (auto it = queue.begin(); it != queue.end();)
    {
        if (! it->second.isStep && it->second.midi.isNoteOff())
        {
            sendLocked (it->second.midi);
            it = queue.erase (it);
        }
        else
            ++it;
    }
}

void Engine::startLocked()
{
    pendingStart = false;
    ticks = 0;
    playing = true;
    for (auto& p : session.pages)
        p.playhead = 0;
    if (session.clock == ClockMode::Send && clockOutName.isNotEmpty())
    {
        const uint8_t start = 0xfa;
        ports.send (clockOutName, &start, 1);
    }
}

void Engine::stopLocked()
{
    const bool was = playing.exchange (false);
    pendingStart = false;
    // end every sounding note now, drop pending steps
    for (auto& [t, item] : queue)
        if (! item.isStep && item.midi.isNoteOff())
            sendLocked (item.midi);
    queue.clear();
    if (was && session.clock == ClockMode::Send && clockOutName.isNotEmpty())
    {
        const uint8_t stopByte = 0xfc;
        ports.send (clockOutName, &stopByte, 1);
    }
}

// ---------------------------------------------------------------------------
void Engine::sendLocked (const MidiEvent& e)
{
    ports.send (e.port, e.bytes, e.size);
    if (onNote && (e.isNoteOn() || e.isNoteOff()))
        onNote (e.page, e.bytes[1], e.isNoteOn() ? e.bytes[2] : 0);
}

void Engine::tickLocked (double t, double tickMs)
{
    if (session.clock == ClockMode::Send && clockOutName.isNotEmpty())
    {
        const uint8_t clk = 0xf8;
        ports.send (clockOutName, &clk, 1);
    }
    if (ticks % 6 == 0)
    {
        Item step;
        step.isStep = true;
        step.sixteenth = ticks / 6;
        step.sixteenthMs = tickMs * 6.0;
        queue.emplace (t + swingOffset (session.swing, step.sixteenth, step.sixteenthMs), step);
    }
    ++ticks;
}

void Engine::processDueLocked (double now)
{
    while (! queue.empty() && queue.begin()->first <= now)
    {
        auto [due, item] = *queue.begin();
        queue.erase (queue.begin());
        if (! item.isStep)
        {
            sendLocked (item.midi);
            continue;
        }
        std::vector<MidiEvent> events;
        playSixteenth (session, item.sixteenth, item.sixteenthMs, events);
        // offs first, so a note retriggered on this step isn't cut by a late off
        for (auto& e : events)
            if (e.delayMs <= 0 && ! e.isNoteOn())
                sendLocked (e);
        for (auto& e : events)
        {
            if (e.delayMs > 0)
            {
                Item off;
                off.midi = e;
                queue.emplace (due + e.delayMs, off);
            }
            else if (e.isNoteOn())
                sendLocked (e);
        }
    }
}

void Engine::run()
{
    while (! threadShouldExit())
    {
        double wakeAt;
        {
            const juce::ScopedLock sl (lock);
            const double now = nowMs();
            const bool internal = session.clock != ClockMode::Receive;
            // In send mode the clock runs even while stopped, so whatever follows
            // it already knows the tempo when Start arrives.
            const bool clockRunning = internal && (playing || sendingClockLocked());
            if (clockRunning)
            {
                if (now - nextTick > 200.0)   // stalled (sleep, debugger) or just started: don't race to catch up
                    nextTick = now;
                while (nextTick <= now)
                {
                    const double tm = tickMsLocked();
                    if (pendingStart)
                        startLocked();   // sends Start right before this tick
                    if (playing)
                        tickLocked (nextTick, tm);
                    else
                    {
                        const uint8_t clk = 0xf8;
                        ports.send (clockOutName, &clk, 1);
                    }
                    nextTick += tm;
                }
            }
            processDueLocked (now);
            wakeAt = now + 50.0;
            if (clockRunning)
                wakeAt = std::min (wakeAt, nextTick);
            if (! queue.empty())
                wakeAt = std::min (wakeAt, queue.begin()->first);
        }
        // Coarse wait, then a short spin for sub-millisecond accuracy.
        const double left = wakeAt - nowMs();
        if (left > 2.0)
            wake.wait ((int) (left - 1.5));
        else
            while (nowMs() < wakeAt && ! threadShouldExit())
                juce::Thread::yield();
    }
}

// ---------------------------------------------------------------------------
void Engine::setClockInput (const juce::String& name)
{
    if (clockIn != nullptr)
    {
        clockIn->stop();
        clockIn.reset();
    }
    clockInName = name;
    for (auto& d : juce::MidiInput::getAvailableDevices())
        if (d.name == name)
            if ((clockIn = juce::MidiInput::openDevice (d.identifier, this)) != nullptr)
                clockIn->start();
}

void Engine::setClockOutput (const juce::String& name)
{
    const juce::ScopedLock sl (lock);
    clockOutName = name;
}

void Engine::handleIncomingMidiMessage (juce::MidiInput*, const juce::MidiMessage& m)
{
    if (m.getRawDataSize() != 1)
        return;
    const uint8_t b = m.getRawData()[0];
    const double now = nowMs();
    const juce::ScopedLock sl (lock);
    if (session.clock != ClockMode::Receive)
        return;
    switch (b)
    {
        case 0xfa:   // start
            stopLocked();
            startLocked();
            lastExternalTick = 0;
            break;
        case 0xfb:   // continue
            playing = true;
            break;
        case 0xfc:   // stop
            stopLocked();
            break;
        case 0xf8:   // clock
        {
            if (lastExternalTick > 0)
            {
                const double dt = now - lastExternalTick;
                if (dt > 0.5 && dt < 250.0)
                    externalTickMs = externalTickMs <= 0 ? dt : externalTickMs * 0.9 + dt * 0.1;
                if (externalTickMs > 0)
                    measuredBpm = 60000.0 / (externalTickMs * 24.0);
            }
            lastExternalTick = now;
            if (playing)
                tickLocked (now, externalTickMs > 0 ? externalTickMs : tickMsLocked());
            break;
        }
        default: break;
    }
    wake.signal();
}
} // namespace mn
