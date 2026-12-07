#include "engine/SerialOsc.h"

#include <algorithm>

namespace mn
{
static constexpr int kSerialoscPort = 12002;
static const char* kHost = "127.0.0.1";

static int bindFreePort (juce::OSCReceiver& r, int from)
{
    for (int p = from; p < from + 200; ++p)
        if (r.connect (p))
            return p;
    return 0;
}

static int intArg (const juce::OSCMessage& m, int i)
{
    if (i >= m.size())
        return 0;
    const auto& a = m[i];
    return a.isInt32() ? a.getInt32() : a.isFloat32() ? (int) a.getFloat32() : 0;
}

static juce::String strArg (const juce::OSCMessage& m, int i)
{
    return i < m.size() && m[i].isString() ? m[i].getString() : juce::String();
}

// ---------------------------------------------------------------------------
struct SerialOsc::Device : juce::OSCReceiver::Listener<juce::OSCReceiver::MessageLoopCallback>
{
    SerialOsc& owner;
    juce::String id, type, prefix;
    int devicePort = 0, listenPort = 0;
    int width = 0, height = 0;
    juce::OSCReceiver receiver;
    juce::OSCSender sender;
    std::map<int, std::array<uint8_t, 64>> sent;   // last quad per x offset
    bool softRotate = false;   // 40h: serialosc turns its LEDs but not its keys, so the app turns both
    int appRotation = 0;

    Device (SerialOsc& o) : owner (o) {}
    ~Device() override
    {
        receiver.removeListener (this);
        receiver.disconnect();
    }

    void oscMessageReceived (const juce::OSCMessage& m) override { owner.deviceMessage (*this, m); }

    bool ready() const { return width > 0 && height > 0; }

    void setup (int rotation)
    {
        sender.connect (kHost, devicePort);
        sender.send ("/sys/port", (juce::int32) listenPort);
        sender.send ("/sys/host", juce::String (kHost));
        sender.send ("/sys/prefix", prefix);
        if (softRotate)
        {
            if (rotation >= 0)
            {
                appRotation = rotation;
                sender.send ("/sys/rotation", (juce::int32) 0);
            }
        }
        else if (rotation >= 0)
            sender.send ("/sys/rotation", (juce::int32) rotation);
        sender.send ("/sys/info", juce::String (kHost), (juce::int32) listenPort);
    }

    void rotate (int rotation)
    {
        if (softRotate)
        {
            appRotation = rotation;
            sender.send ("/sys/rotation", (juce::int32) 0);
            sent.clear();
            return;
        }
        sender.send ("/sys/rotation", (juce::int32) rotation);
        sender.send ("/sys/info", juce::String (kHost), (juce::int32) listenPort);   // the size may swap
        sent.clear();
    }

    void clear()
    {
        sender.send (prefix + "/grid/led/all", (juce::int32) 0);
        sent.clear();
    }
};

// ---------------------------------------------------------------------------
SerialOsc::SerialOsc()
{
    if (offline)
        return;
    listenPort = bindFreePort (receiver, 13100);
    receiver.addListener (this);
    serialosc.connect (kHost, kSerialoscPort);
    query();
    startTimer (3000);
}

SerialOsc::~SerialOsc()
{
    stopTimer();
    for (auto& d : devs)
        d->clear();
    receiver.removeListener (this);
}

void SerialOsc::query()
{
    if (listenPort == 0)
        return;
    serialosc.send ("/serialosc/list", juce::String (kHost), (juce::int32) listenPort);
    serialosc.send ("/serialosc/notify", juce::String (kHost), (juce::int32) listenPort);
}

void SerialOsc::timerCallback()
{
    // serialosc may start after us, and a notify request only lasts for one
    // notification, so ask again now and then. It costs one small packet.
    query();
    for (auto& d : devs)
        if (! d->ready())
            d->setup (prefs[d->id].rotation);
}

void SerialOsc::oscMessageReceived (const juce::OSCMessage& m)
{
    const auto addr = m.getAddressPattern().toString();
    if (addr == "/serialosc/device" || addr == "/serialosc/add")
    {
        answered = true;
        added (strArg (m, 0), strArg (m, 1), intArg (m, 2));
        if (addr == "/serialosc/add")
            query();
    }
    else if (addr == "/serialosc/remove")
    {
        answered = true;
        removed (strArg (m, 0));
        query();
    }
}

bool SerialOsc::onOffOnly (const juce::String& id, const juce::String& type)
{
    if (type.containsIgnoreCase ("40h") || id.startsWithIgnoreCase ("m40h"))
        return true;
    if (! id.startsWithIgnoreCase ("m"))
        return false;
    const auto rest = id.substring (1);
    for (auto* size : { "64", "128", "256" })
        if (rest.startsWith (juce::String (size) + "-") || rest.startsWith (juce::String (size) + "_"))
            return true;
    return false;
}

SerialOsc::Prefs& SerialOsc::prefsFor (const juce::String& id, const juce::String& type)
{
    auto it = prefs.find (id);
    if (it == prefs.end())
    {
        Prefs p;
        p.mono = onOffOnly (id, type);
        int maxOrder = -1;
        for (auto& [k, v] : prefs)
            maxOrder = std::max (maxOrder, v.order);
        p.order = maxOrder + 1;
        it = prefs.emplace (id, p).first;
    }
    return it->second;
}

void SerialOsc::added (const juce::String& id, const juce::String& type, int port)
{
    if (id.isEmpty() || port <= 0 || type.containsIgnoreCase ("arc"))
        return;
    for (auto& d : devs)
        if (d->id == id)
        {
            if (d->devicePort != port)   // serialosc restarted
            {
                d->devicePort = port;
                d->setup (prefs[d->id].rotation);
            }
            return;
        }

    auto d = std::make_unique<Device> (*this);
    d->id = id;
    d->type = type;
    d->devicePort = port;
    d->prefix = "/mn" + juce::String (nextPrefix++);
    d->softRotate = type.containsIgnoreCase ("40h") || id.startsWithIgnoreCase ("m40h");
    d->listenPort = bindFreePort (d->receiver, 13300);
    if (d->listenPort == 0)
        return;
    d->receiver.addListener (d.get());
    if (onOffOnly (id, type))
        prefsFor (id, type).mono = true;   // whatever was saved: the hardware can't do levels
    else
        prefsFor (id, type);
    d->setup (prefs[id].rotation);
    devs.push_back (std::move (d));
    changed();
}

void SerialOsc::removed (const juce::String& id)
{
    auto it = std::find_if (devs.begin(), devs.end(), [&] (auto& d) { return d->id == id; });
    if (it != devs.end())
    {
        devs.erase (it);
        changed();
    }
}

void SerialOsc::deviceMessage (Device& d, const juce::OSCMessage& m)
{
    const auto addr = m.getAddressPattern().toString();
    if (addr == d.prefix + "/grid/key")
    {
        if (! onKey)
            return;
        auto act = ordered (true);
        auto pos = std::find (act.begin(), act.end(), &d);
        if (pos == act.end())
            return;
        int x = intArg (m, 0), y = intArg (m, 1);
        if (d.softRotate && x >= 0 && x < 8 && y >= 0 && y < 8)
            rotateFromDevice (d.appRotation, intArg (m, 0), intArg (m, 1), x, y);
        int col = 0, row = 0;
        if (layout().keyToCell ((int) (pos - act.begin()), x, y, col, row))
            onKey (col, row, intArg (m, 2) != 0);
    }
    else if (addr == "/sys/size")
    {
        const int w = intArg (m, 0), h = intArg (m, 1);
        if (w != d.width || h != d.height)
        {
            d.width = w;
            d.height = h;
            if (d.ready())
                d.clear();
            changed();
        }
    }
    else if (addr == "/sys/rotation")
    {
        auto& p = prefs[d.id];
        const int r = ((intArg (m, 0) % 360) + 360) % 360;
        if (p.rotation < 0)   // first time: keep the rotation serialosc already had
        {
            p.rotation = r;
            changed();
        }
        if (d.softRotate)
        {
            d.appRotation = p.rotation;
            if (r != 0)
                d.rotate (p.rotation);   // serialosc back to 0, the app does the turning
        }
    }
}

std::vector<SerialOsc::Device*> SerialOsc::ordered (bool onlyActive) const
{
    std::vector<Device*> v;
    for (auto& d : devs)
    {
        auto it = prefs.find (d->id);
        const bool en = it == prefs.end() || it->second.enabled;
        if (! onlyActive || (en && d->ready()))
            v.push_back (d.get());
    }
    std::stable_sort (v.begin(), v.end(), [this] (Device* a, Device* b) {
        auto pa = prefs.at (a->id), pb = prefs.at (b->id);
        if (pa.enabled != pb.enabled)
            return pa.enabled;
        return pa.order < pb.order;
    });
    return v;
}

std::vector<SerialOsc::Info> SerialOsc::devices() const
{
    std::vector<Info> out;
    for (auto* d : ordered (false))
        out.push_back ({ d->id, d->type, d->width, d->height, d->ready(), onOffOnly (d->id, d->type), prefs.at (d->id) });
    return out;
}

GridLayout SerialOsc::layout() const
{
    std::vector<GridSlot> slots;
    for (auto* d : ordered (true))
        slots.push_back ({ d->width, prefs.at (d->id).mono });
    GridLayout l;
    l.setSlots (slots);
    return l;
}

void SerialOsc::setPrefs (const juce::String& id, const Prefs& p)
{
    const int oldRotation = prefs[id].rotation;
    prefs[id] = p;
    if (p.rotation >= 0 && p.rotation != oldRotation)
        for (auto& d : devs)
            if (d->id == id)
                d->rotate (p.rotation);
    redrawAll();
    for (auto& d : devs)
        if (d->id == id && ! p.enabled)
            d->clear();
    changed();
}

void SerialOsc::move (const juce::String& id, int delta)
{
    auto v = ordered (false);
    auto it = std::find_if (v.begin(), v.end(), [&] (Device* d) { return d->id == id; });
    if (it == v.end())
        return;
    const int i = (int) (it - v.begin()), j = i + delta;
    if (j < 0 || j >= (int) v.size())
        return;
    std::swap (v[(size_t) i], v[(size_t) j]);
    for (int k = 0; k < (int) v.size(); ++k)
        prefs[v[(size_t) k]->id].order = k;
    redrawAll();
    changed();
}

void SerialOsc::changed()
{
    if (onDevicesChanged)
        onDevicesChanged();
}

juce::var SerialOsc::prefsToVar() const
{
    auto* o = new juce::DynamicObject();
    for (auto& [id, p] : prefs)
    {
        auto* po = new juce::DynamicObject();
        po->setProperty ("mono", p.mono);
        po->setProperty ("enabled", p.enabled);
        po->setProperty ("order", p.order);
        po->setProperty ("rotation", p.rotation);
        o->setProperty (id, juce::var (po));
    }
    return juce::var (o);
}

void SerialOsc::prefsFromVar (const juce::var& v)
{
    if (auto* o = v.getDynamicObject())
        for (auto& [name, pv] : o->getProperties())
        {
            Prefs p;
            p.mono = (bool) pv["mono"];
            p.enabled = pv["enabled"].isVoid() || (bool) pv["enabled"];
            p.order = (int) pv["order"];
            p.rotation = pv["rotation"].isVoid() ? -1 : (int) pv["rotation"];
            prefs[name.toString()] = p;
        }
}

void SerialOsc::redrawAll()
{
    for (auto& d : devs)
        d->sent.clear();
}

void SerialOsc::draw (const std::vector<uint8_t>& levels, int width, const std::vector<uint8_t>& monoLevels)
{
    int offset = 0;
    for (auto* d : ordered (true))
    {
        const bool mono = prefs.at (d->id).mono;
        const auto& src = mono ? monoLevels : levels;
        for (int qx = 0; qx < d->width; qx += 8)
        {
            auto q = quad (src, width, offset + qx);
            if (d->softRotate && d->appRotation != 0)
                q = rotateQuad (q, d->appRotation);
            auto it = d->sent.find (qx);
            if (it != d->sent.end() && it->second == q)
                continue;
            d->sent[qx] = q;
            if (mono)
            {
                juce::OSCMessage msg (d->prefix + "/grid/led/map", (juce::int32) qx, (juce::int32) 0);
                for (auto row : monoQuad (q))
                    msg.addInt32 (row);
                d->sender.send (msg);
            }
            else
            {
                juce::OSCMessage msg (d->prefix + "/grid/led/level/map", (juce::int32) qx, (juce::int32) 0);
                for (auto l : q)
                    msg.addInt32 (l);
                d->sender.send (msg);
            }
        }
        offset += d->width;
    }
}
} // namespace mn
