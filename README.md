# Multinome

A step sequencer for monome grids, with MIDI and OSC out. Plug in one or more
grids and they join left to right into one wide surface. Each **page** is an
8-row pattern that plays at the same time as the others:

| Page | Rows are | Notes |
|---|---|---|
| **Drum** | one drum sound each (name + MIDI note) | GM kit on channel 10 to start |
| **Notes** | scale degrees from a bottom note | 13 scales |
| **Chords** | one chord each (root, type, inversion) | "fill" sets I-VII of a key |
| **Controller** | a CC fader per step | press the top pad again to skip a step |

On the grid (and on screen), a press cycles a step through three velocities
(40 / 80 / 127) and off; a long press (half a second) clears it. Varibright
grids show velocity as brightness and the playhead as a dim column; grids with
on/off LEDs (like the 40h) show notes lit and the playhead column inverted.
Pages longer than the grid surface follow the playhead a window at a time.

Each page has its own MIDI output, channel, length (1-64 steps), step size
(1/16 to 1 bar), gate and mute. With **fit grids** on (the default), a page's
length follows the width of the connected grids, so plugging in another grid
makes the patterns longer; steps past the length are kept, not deleted.

The transport has a typed BPM box, swing (50-75 %), and clock:
- **internal**: Multinome's own tempo.
- **send**: also sends MIDI clock to a port. Like a hardware sequencer, the
  clock keeps running while stopped, so followers already have the tempo; Start
  goes out on the next tick when you press play.
- **receive**: follows MIDI clock and start/stop from an input.

Controller pages have a **map** button that sends their CC once, for a DAW's
MIDI map (in Ableton: turn on Remote for the input, Cmd+M, click a control,
press map).

On macOS and Linux the app has its own virtual MIDI port called **Multinome**.

## Download

Get the latest build from [Releases](https://github.com/baconjuice/Multinome/releases): one zip for macOS 11 or
later, Apple Silicon and Intel. Copy `Multinome.app` to `/Applications`. Multinome needs
[serialosc](https://monome.org/docs/serialosc/setup/) installed and running.

The build is free and not notarized by Apple, so macOS blocks it the first time. Clear the download flag once
in Terminal (or right-click the app and choose **Open**):

```bash
xattr -dr com.apple.quarantine /Applications/Multinome.app
```

## Grids

Multinome talks to [serialosc](https://monome.org/docs/serialosc/setup/), which
must be installed and running. The **grids** button lists what serialosc
reports: set each grid's LED type (varibright or on/off), its rotation, the
order they're joined in, and whether to use it. 40h kits and older-edition
grids (serialosc ids like m64_0242) are always on/off. A 40h's rotation is done
by the app, because serialosc turns its LEDs but not its keys. Colour on RGB grids (such as a NeoTrellis
monome) comes from the grid's own colour theme; the app sends brightness levels.

## OSC

Optional, in the grids panel. In (default port 8000):
`/multinome/play`, `/multinome/stop`, `/multinome/reset`, `/multinome/bpm f`,
`/multinome/page i` (0-based). Out (default 127.0.0.1:9000):
`/multinome/note page note velocity` (velocity 0 = note off).

## Sessions

The app keeps your work between launches (autosave) and saves sessions as
`.multinome` files (JSON) from the **file** menu. Space starts and stops,
1-9 pick a page, Cmd+S saves.

## Building

Needs CMake 3.22+ and a C++20 compiler. JUCE is a submodule.

```bash
git clone --recursive https://github.com/baconjuice/Multinome.git
cd Multinome
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j8
build/mn_tests_artefacts/Release/mn_tests
```

The app is `build/Multinome_artefacts/Release/Multinome.app` on macOS.

### Raspberry Pi and Linux

Multinome builds on Linux too, including a Raspberry Pi (Pi 4 or 5, 64-bit
Raspberry Pi OS with the desktop). It has been tested on a Pi 5 with three
grids: playback, MIDI out and clock timing all work. On the Pi:

```bash
git clone --recursive https://github.com/baconjuice/Multinome.git
cd Multinome
./Tools/build-linux.sh install
```

The script installs the build packages (it asks for your password), builds the
app, runs the tests and adds Multinome to the desktop menu. The first build takes
roughly 15-30 minutes on a Pi 4. The app ends up in
`build/Multinome_artefacts/Release/Multinome`.

You also need serialosc, which on Linux is built from source (see
[monome's serialosc setup](https://monome.org/docs/serialosc/setup/)). On a Pi 5
this worked:

```bash
sudo apt-get install -y git liblo-dev libudev-dev libavahi-compat-libdnssd-dev libuv1-dev libncurses-dev

git clone https://github.com/monome/libmonome.git
cd libmonome && ./waf configure && ./waf && sudo ./waf install && cd ..

git clone https://github.com/monome/serialosc.git
cd serialosc && git submodule update --init --recursive
./waf configure && ./waf && sudo ./waf install && cd ..

sudo ldconfig
serialoscd
```

Two things that trip it up:
- libmonome fails on `test_arc` with `curses.h: No such file or directory`
  without `libncurses-dev`.
- Older guides pass `--enable-system-libuv` to serialosc's configure. The current
  serialosc has no such option and builds its bundled libuv instead.

The clock is tightest with real-time priority, which Linux only gives to users
allowed to have it. Optional, once:

```bash
echo '@audio - rtprio 95' | sudo tee /etc/security/limits.d/99-multinome.conf
sudo usermod -aG audio "$USER"
```

Then log out and back in. Without it, Multinome runs its clock at normal high
priority. On Linux the virtual **Multinome** MIDI port is an ALSA port that other
apps can connect to.

Diagnostics (run from Terminal; the binary is in `Multinome.app/Contents/MacOS/`):
- `Multinome --grids` lists the grids serialosc reports. Don't run it while
  Multinome is open: it takes the grids over.
- `Multinome --listen ["input"]` shows the MIDI arriving on an input for 4 s
  (default: the Multinome port), with note and clock timing.
- `Multinome --send "output" <channel> <note>...` plays test notes.
- `Multinome --timing [swing] [send]` plays a test pattern (and clock with
  `send`) on a "Multinome Test" port; measure it with
  `Multinome --listen "Multinome Test"`.

The icon is generated by `Tools/make_icon.py`.

## History

Multinome started as a Python/Tkinter app
([MultinomeSeq](https://github.com/baconjuice/MultinomeSeq), tags `v2.6` and
`python-final`). This is a rewrite in C++ with JUCE.

## License

Not chosen yet. The Python version was GPL; this one is built with
[JUCE](https://juce.com), which is free under the AGPLv3.
