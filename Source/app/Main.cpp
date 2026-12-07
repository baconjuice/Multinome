// Multinome: a step sequencer for monome grids, with MIDI and OSC out.

#include "app/MainComponent.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <cstdio>

class MultinomeApp : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override { return "Multinome"; }
    const juce::String getApplicationVersion() override { return JUCE_APPLICATION_VERSION_STRING; }
    bool moreThanOneInstanceAllowed() override { return getCommandLineParameters().contains ("--render") || getCommandLineParameters().contains ("--grids") || getCommandLineParameters().contains ("--timing") || getCommandLineParameters().contains ("--listen") || getCommandLineParameters().contains ("--send"); }

    void initialise (const juce::String& cmd) override
    {
        juce::LookAndFeel::setDefaultLookAndFeel (&look);

        // Multinome --render out.png [width height [page]]: draws the window with a demo pattern, headless.
        auto args = juce::StringArray::fromTokens (cmd, true);
        mn::SerialOsc::offline = args.size() >= 1 && (args[0] == "--render" || args[0] == "--timing" || args[0] == "--listen" || args[0] == "--send");
        if (args.size() >= 2 && args[0] == "--render")
        {
            MainComponent m;
            if (args.size() >= 4)
                m.setSize (args[2].getIntValue(), args[3].getIntValue());
            m.loadDemo (args.size() >= 5 ? args[4].getIntValue() : 0);
            m.refreshNow();
            auto img = m.createComponentSnapshot (m.getLocalBounds(), true, 2.0f);
            juce::File out (args[1].unquoted());
            out.deleteFile();
            juce::FileOutputStream os (out);
            juce::PNGImageFormat().writeImageToStream (img, os);
            os.flush();
            setApplicationReturnValue (0);
            quit();
            return;
        }
        // Timing check, two processes:
        //   Multinome --listen [input]   shows and measures notes arriving on an input (default: the Multinome port) for 4 s
        //   Multinome --timing [swing]   plays 16ths at 120 bpm on the Multinome port for 3 s
        if (args.size() >= 1 && args[0] == "--timing")
        {
            mn::MidiPorts::virtualName = "Multinome Test";
            engineProbe = std::make_unique<mn::Engine>();
            {
                const juce::ScopedLock sl (engineProbe->lock);
                auto& s = engineProbe->session;
                s = mn::Session {};
                auto p = mn::Page::make (mn::PageKind::Drum, "T");
                for (int i = 0; i < 16; ++i)
                    p.steps[0][(size_t) i] = 100;
                s.pages.push_back (p);
                s.bpm = 120;
                s.swing = juce::jlimit (50, 75, args[1].getIntValue() > 0 ? args[1].getIntValue() : 50);
                if (args.contains ("send"))
                    s.clock = mn::ClockMode::Send;
            }
            if (args.contains ("send"))
            {
                // clock runs 1 s stopped, 2 s playing, 1 s stopped again
                engineProbe->setClockOutput (mn::kDefaultPort);
                juce::Timer::callAfterDelay (1000, [this] { engineProbe->play(); });
                juce::Timer::callAfterDelay (3000, [this] { engineProbe->stop(); });
                juce::Timer::callAfterDelay (4000, [this] { engineProbe.reset(); quit(); });
                return;
            }
            juce::Thread::sleep (300);   // let the listener see the port
            engineProbe->play();
            juce::Timer::callAfterDelay (3000, [this] {
                engineProbe->stop();
                engineProbe.reset();
                quit();
            });
            return;
        }
        // Multinome --send "<output>" <channel 1-16> <note>...: plays each note once, half a second apart.
        if (args.size() >= 4 && args[0] == "--send")
        {
            const auto port = args[1].unquoted();
            std::unique_ptr<juce::MidiOutput> out;
            for (auto& d : juce::MidiOutput::getAvailableDevices())
                if (d.name == port)
                    out = juce::MidiOutput::openDevice (d.identifier);
            if (out == nullptr)
                std::printf ("can't open %s\n", port.toRawUTF8());
            else
                for (int i = 3; i < args.size(); ++i)
                {
                    const int ch = args[2].getIntValue(), note = args[i].getIntValue();
                    out->sendMessageNow (juce::MidiMessage::noteOn (ch, note, (juce::uint8) 110));
                    juce::Thread::sleep (150);
                    out->sendMessageNow (juce::MidiMessage::noteOff (ch, note));
                    std::printf ("sent note %d on channel %d to %s\n", note, ch, port.toRawUTF8());
                    std::fflush (stdout);
                    juce::Thread::sleep (350);
                }
            quit();
            return;
        }
        if (args.size() >= 1 && args[0] == "--listen")
        {
            struct Rx : juce::MidiInputCallback
            {
                juce::CriticalSection l;
                std::vector<double> ons;
                int offs = 0, shown = 0, clocks = 0;
                double lastClock = 0;
                std::vector<double> clockGaps;
                void handleIncomingMidiMessage (juce::MidiInput*, const juce::MidiMessage& m) override
                {
                    const juce::ScopedLock sl (l);
                    const double t = juce::Time::getMillisecondCounterHiRes();
                    if (m.isMidiClock())
                    {
                        if (lastClock > 0) clockGaps.push_back (t - lastClock);
                        lastClock = t;
                        ++clocks;
                    }
                    if (m.isMidiStart() || m.isMidiStop())
                    {
                        std::printf ("  %s after %d clocks, %.2f ms after the last clock\n", m.isMidiStart() ? "START" : "STOP", clocks, lastClock > 0 ? t - lastClock : -1.0);
                        std::fflush (stdout);
                    }
                    if (m.isNoteOn()) ons.push_back (t);
                    if (m.isNoteOff()) ++offs;
                    if (shown < 12 && ! m.isMidiClock() && ! m.isMidiStart() && ! m.isMidiStop())
                    {
                        ++shown;
                        std::printf ("  %s\n", m.getDescription().toRawUTF8());
                        std::fflush (stdout);
                    }
                }
            };
            static Rx rx;
            for (int tries = 0; tries < 60 && timingIn == nullptr; ++tries)
            {
                const juce::String want = args.size() >= 2 ? args.joinIntoString (" ", 1).unquoted() : juce::String (mn::kDefaultPort);
                for (auto& d : juce::MidiInput::getAvailableDevices())
                    if (d.name == want)
                        timingIn = juce::MidiInput::openDevice (d.identifier, &rx);
                if (timingIn == nullptr)   // let CoreMIDI tell us about new ports
                    juce::MessageManager::getInstance()->runDispatchLoopUntil (50);
            }
            if (timingIn == nullptr)
            {
                std::printf ("no such input. Inputs:\n");
                for (auto& d : juce::MidiInput::getAvailableDevices()) std::printf ("  %s\n", d.name.toRawUTF8());
                std::printf ("Outputs:\n");
                for (auto& d : juce::MidiOutput::getAvailableDevices()) std::printf ("  %s\n", d.name.toRawUTF8());
                quit();
                return;
            }
            timingIn->start();
            std::printf ("listening\n");
            std::fflush (stdout);
            juce::Timer::callAfterDelay (4500, [this] {
                const juce::ScopedLock sl (rx.l);
                std::vector<double> d;
                for (size_t i = 1; i < rx.ons.size(); ++i)
                    d.push_back (rx.ons[i] - rx.ons[i - 1]);
                std::printf ("%d note-ons, %d note-offs, %d clocks\n", (int) rx.ons.size(), rx.offs, rx.clocks);
                if (! rx.clockGaps.empty())
                {
                    double lo = 1e9, hi = 0, sum = 0;
                    for (auto g : rx.clockGaps) { lo = std::min (lo, g); hi = std::max (hi, g); sum += g; }
                    std::printf ("clock gaps %.3f..%.3f ms, mean %.3f (%.2f bpm)\n", lo, hi, sum / (double) rx.clockGaps.size(), 60000.0 / (sum / (double) rx.clockGaps.size() * 24.0));
                }
                double sum = 0, worst = 0, lo = 1e9, hi = 0;
                for (auto x : d) { sum += x; lo = std::min (lo, x); hi = std::max (hi, x); }
                for (size_t i = 0; i + 1 < d.size(); i += 2)
                    worst = std::max (worst, std::abs (d[i] + d[i + 1] - 250.0));   // a pair of 16ths = 250 ms at 120 bpm
                if (! d.empty())
                    std::printf ("gaps %.2f..%.2f ms, mean %.3f, worst pair error %.3f ms\n", lo, hi, sum / (double) d.size(), worst);
                std::fflush (stdout);
                timingIn->stop();
                timingIn.reset();
                quit();
            });
            return;
        }
        // Multinome --grids: lists the grids serialosc reports (2 s), headless.
        if (args.size() >= 1 && args[0] == "--grids")
        {
            probe = std::make_unique<mn::SerialOsc>();
            juce::Timer::callAfterDelay (2000, [this] {
                std::printf ("serialosc %s\n", probe->serialoscAnswered() ? "answered" : "did not answer");
                for (auto& d : probe->devices())
                    std::printf ("  %s  %s  %dx%d%s\n", d.id.toRawUTF8(), d.type.toRawUTF8(), d.width, d.height, d.ready ? "" : "  (no size yet)");
                std::printf ("surface width %d\n", probe->layout().totalWidth());
                std::fflush (stdout);
                probe.reset();
                quit();
            });
            return;
        }
        window = std::make_unique<Window>();
    }

    void shutdown() override
    {
        if (window != nullptr)
            window->main->saveState();
        window.reset();
        juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
    }

    void systemRequestedQuit() override { quit(); }

private:
    struct Window : juce::DocumentWindow
    {
        Window() : juce::DocumentWindow ("Multinome", ui::colours::background, juce::DocumentWindow::allButtons)
        {
            setUsingNativeTitleBar (true);
            main = new MainComponent();
            setContentOwned (main, true);
            setResizable (true, true);
            setResizeLimits (1100, 680, 3000, 2000);
            centreWithSize (getWidth(), getHeight());
            setVisible (true);
            main->grabKeyboardFocus();
        }
        void closeButtonPressed() override { juce::JUCEApplication::getInstance()->systemRequestedQuit(); }
        MainComponent* main = nullptr;
    };

    ui::Look look;
    std::unique_ptr<mn::SerialOsc> probe;
    std::unique_ptr<mn::Engine> engineProbe;
    std::unique_ptr<juce::MidiInput> timingIn;
    std::unique_ptr<Window> window;
};

START_JUCE_APPLICATION (MultinomeApp)
