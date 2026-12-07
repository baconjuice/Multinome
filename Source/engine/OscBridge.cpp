#include "engine/OscBridge.h"

namespace mn
{
OscBridge::OscBridge() { receiver.addListener (this); }

OscBridge::~OscBridge()
{
    const juce::ScopedLock sl (sendLock);
    sending = false;
    receiver.removeListener (this);
    receiver.disconnect();
}

juce::String OscBridge::apply (const Settings& s)
{
    const juce::ScopedLock sl (sendLock);
    sending = false;
    receiver.disconnect();
    sender.disconnect();
    settings = s;
    if (! s.enabled)
        return {};
    juce::String err;
    if (! receiver.connect (s.listenPort))
        err = "OSC: port " + juce::String (s.listenPort) + " is in use.";
    if (sender.connect (s.sendHost, s.sendPort))
        sending = true;
    else
        err += (err.isEmpty() ? "" : " ") + juce::String ("OSC: can't send to ") + s.sendHost + ":" + juce::String (s.sendPort) + ".";
    return err;
}

void OscBridge::note (int page, int n, int velocity)
{
    const juce::ScopedLock sl (sendLock);
    if (sending)
        sender.send ("/multinome/note", (juce::int32) page, (juce::int32) n, (juce::int32) velocity);
}

void OscBridge::oscMessageReceived (const juce::OSCMessage& m)
{
    const auto a = m.getAddressPattern().toString();
    auto num = [&] () -> double {
        if (m.isEmpty())
            return 0;
        return m[0].isFloat32() ? m[0].getFloat32() : m[0].isInt32() ? (double) m[0].getInt32() : 0.0;
    };
    if (a == "/multinome/play" && onPlay) onPlay();
    else if (a == "/multinome/stop" && onStop) onStop();
    else if (a == "/multinome/reset" && onReset) onReset();
    else if (a == "/multinome/bpm" && onBpm && ! m.isEmpty()) onBpm (num());
    else if (a == "/multinome/page" && onPage && ! m.isEmpty()) onPage ((int) num());
}

juce::var OscBridge::toVar() const
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("enabled", settings.enabled);
    o->setProperty ("listenPort", settings.listenPort);
    o->setProperty ("sendHost", settings.sendHost);
    o->setProperty ("sendPort", settings.sendPort);
    return juce::var (o);
}

OscBridge::Settings OscBridge::fromVar (const juce::var& v)
{
    Settings s;
    if (! v.isObject())
        return s;
    s.enabled = (bool) v["enabled"];
    s.listenPort = juce::jlimit (1, 65535, (int) v.getProperty ("listenPort", 8000));
    s.sendHost = v.getProperty ("sendHost", "127.0.0.1").toString();
    s.sendPort = juce::jlimit (1, 65535, (int) v.getProperty ("sendPort", 9000));
    return s;
}
} // namespace mn
