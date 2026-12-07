<p align="center"><picture>
<source media="(prefers-color-scheme: dark)" srcset="assets/drumtonic/stack-su-scuro.svg">
<img src="assets/drumtonic/stack-su-chiaro.svg" width="260" alt="Drumtonic">
</picture></p>

# Drumtonic

**Turn the M-Vave FM-1 into a drum machine.** Ten synthesized drum channels, a 64-step sequencer with p-locks,
conditions, micro timing and ratchets, beat repeat, a reverb with five types, a tape delay and a master compressor. It all runs
on the instrument itself, with no computer and no samples, and plays through its own output.

<p align="center">
<img src="docs/screens/live.png" width="260" alt="LIVE: the pattern, its kit, the channels' meters, tempo and swing on the knobs">
<img src="docs/screens/steps.png" width="260" alt="STEPS: the 10 channels by 16 steps, the playhead, the state band">
<img src="docs/screens/sound.png" width="260" alt="SOUND: a channel's oscillator page, its eight banks">
</p>

**Install it in under a minute from your browser**: open the
[Drumtonic installer](https://fc79.github.io/drumtonic/) in Chrome or Edge, plug in the FM-1 and press two
buttons. [More below](#install).

**Or try it first, without an FM-1**: the same page's [Try](https://fc79.github.io/drumtonic/#try) tab plays
Drumtonic in the browser, the real firmware on a drawn FM-1, with the computer's keyboard, the mouse or a MIDI
controller.

## What it does

### Sound: ten channels, synthesized

- **10 channels**: BD SD CP CH OH LT MT HT RS CY. Each one is an oscillator (sine, triangle or saw, with a pitch
  envelope, an LFO or random modulation) plus a filtered noise (low, band or high pass, with exponential, linear or
  clap envelopes, mono or stereo).
- **24 controls a channel**, in eight banks: the oscillator, its modulation, the amp, the noise and its envelope,
  distortion, EQ, level, pan, choke groups, click. The full list is in [docs/DRUMS.md](docs/DRUMS.md).
- **Three factory kits**: CLASSIC, TIGHT and INDUSTR. There are 16 places for your own kits.
- **A sound library**: 59 ready sounds and 64 places for yours. Scroll the list and the channel plays each sound
  in the running pattern as you go.

<p align="center">
<img src="docs/screens/library.png" width="240" alt="LIBRARY: the sounds, the one chosen playing in the pattern">
<img src="docs/screens/mix.png" width="240" alt="MIX: every channel's level and meter, the sends, the kits on the keys">
</p>

### Sequencer: 32 patterns, up to 64 steps

- **32 patterns** of 10 parts. Each part has its own length, from 1 to 64 steps, so you can loop a 3-step hat
  against a 16-step kick. Past 16 steps, segments over the grid show which 16 are on screen and which are playing.
- **Rate and swing**: 1/16, 1/16T, 1/32 or 1/8T, and swing from 50 to 75 %.
- **Hold a step and turn a knob**. That step gets a **p-lock** of that sound value, a **condition** (a chance from
  5 to 95 %, FILL, NOT FILL, or a cycle from 1:2 to 8:8), **micro timing** (up to 23/24 of a step early or late)
  or a **ratchet** (2 to 8 hits in the step, with RAMP to make each hit louder or softer than the one before).
- **Knob motion**: press REC and turn a knob while it plays. The movement is recorded and plays back on every loop.
- **8 LFOs per pattern**: hold LFO and turn any knob. Each LFO is synced to the bars (1/32 to 16 bars), started
  again by every hit of its channel (TRIG) or free (0.05 to 20 Hz), with a triangle, saw, square or sample & hold
  shape.
- **Live recording**: hits you play on the keys or over MIDI land on the nearest step. Set REC to FREE in SETTINGS
  and each hit also keeps how early or late you played it, as that step's micro timing.
- **QUANT**, per pattern and channel: from 0 % (as you played it) to 100 % (on the grid), heard at once and undone
  just as easily. The steps keep the timing you played, after a SAVE too.
- **Chains**: hold a pattern key and tap others to play them in that order. The next pattern starts when the one
  playing ends.
- **Where the pattern is**: on LIVE a bar across the screen fills up with the pattern, cut every 4 steps. It turns
  white while the next pattern waits.
- **Songs**: 8 songs on HOME's second page, each a list of rows (a pattern or a chain, played 1-64 times, with its
  own mutes), looping or stopping at the end, with its own tempo. Write them with the pattern keys, or press REC and
  play: the song writes itself.
- **Each pattern has its own kit**, effects included, and it loads as the pattern starts.
- **Mute, solo, FILL, copy, paste, clear**, and **undo and redo** of the last change or the last
  pattern picked.

<p align="center">
<img src="docs/screens/step-held.png" width="240" alt="A step held: its condition, 95 %, its micro timing, +6/24, a ratchet of 3 hits and its RAMP, -50 %">
<img src="docs/screens/live-next.png" width="240" alt="LIVE: the next pattern waiting, the bar of where the pattern is, white up to the change">
<img src="docs/screens/lfo.png" width="240" alt="LFO: the pattern's 8 LFOs, one on the bass drum's modulation">
</p>

### Performance

- **Beat repeat**: tap ARP on LIVE, then hold white key 1-4 and the last 1/4, 1/8, 1/16 or 1/32 loops. Let go
  and the pattern is right where it would have been.
- **Note repeat**: tap ARP on STEPS, then hold a channel's key and it repeats at 1/4 to 1/32, triplets included. With REC on, the
  repeats are recorded, one hit a step (with REC on FREE, each with its micro timing).
- **Kits on the keys**: on MIX, the 16 white keys are 16 kits. A tap loads one, GLO + a key saves there, and
  GLO + REC erases the one playing.

### Effects and master

- **Reverb** and **delay** that every channel sends to. The reverb has five types (CLASSIC, PLATE, HALL, ROOM,
  GATED), a predelay up to 100 ms, size, modulation and stereo width. The delay time is a note value, and its TAPE
  control goes from clean to wow, flutter and saturation. It can also run ping-pong, and send its echoes on into
  the reverb (TO REV, in %), and its echo can be crushed down to 1 bit (BITS). Each has a high-pass on its input,
  shown in Hz.
- **Master**: drive, a 24 dB/octave low- and high-pass filter with resonance, and a **compressor**. The compressor
  has threshold, ratio, attack and release in ms, a sidechain high-pass so the kick drives it less, and dry/wet
  for parallel compression, then a gain into a transparent look-ahead limiter at the end.
- **Meters**: every channel's level on MIX and LIVE, and the mix going into the compressor and the limiter, with
  the limiter's cut.

<p align="center">
<img src="docs/screens/reverb.png" width="240" alt="REVERB: decay, predelay, size, tone, the type CLASSIC on ALGORITHM">
<img src="docs/screens/delay.png" width="240" alt="DELAY: time 1/8 dotted, feedback, tone, tape">
<img src="docs/screens/comp.png" width="240" alt="COMP: threshold, ratio, attack, release, the gain reduction, dry/wet">
</p>

### On the panel

- **The screen is made to be read from a distance.** The 4 knobs are along the top, level with the real ones. The
  page is in the middle, and a band along the bottom has the channel's colour (red while recording). A knob you turn
  shows its value large.
- **Hold any button** for 0.4 s to see what it does on that page.
- **Before anything is lost it asks**, in large letters: HOME says no, SEL says yes, in the order they sit on the
  panel.
- **The knobs accelerate**: turn slowly for single steps, quickly to sweep the whole range.
- **The keys light up** with what is playing: each channel's key flashes on its hits, and the white keys follow
  the playhead.

<p align="center"><img src="docs/screens/guide.png" width="240" alt="HOME held: its guide, what each key does with it"></p>

### Connections

- **MIDI over USB**: notes 36-45 in (any channel) and out (channel 10), and MIDI clock, start and stop out. Notes
  also come in on the TRS MIDI jack.
- **In time with your DAW**: set CLOCK to EXT in SETTINGS and the FM-1 starts, stops and keeps time with the DAW's
  MIDI clock, swing and delay included.
- **USB audio**: the computer sees the FM-1 as an audio input and records exactly what it plays, at full level
  (MASTER sets only the jack).
- **Two cores at 320 MHz**: the sound engine uses both of the chip's cores.

## Install

**Back up the flash first.** It writes nothing to the FM-1 and keeps what is unique to your unit:
[docs/BACKUP.md](docs/BACKUP.md). Installing any firmware is at your own risk.

**From the browser** (the easy way). Open the [Drumtonic installer](https://fc79.github.io/drumtonic/) in Chrome
or Edge on a computer (Safari and Firefox have no Web MIDI). Each [release](https://github.com/fc79/drumtonic/releases)
also has it as a single file, `drumtonic-X.Y-installer.html`, which works when opened from disk, even offline. Connect the FM-1 over USB and press **Connect
FM-1**: the page shows what the FM-1 is running now. Then press **Install Drumtonic**. Close any other app that
uses the FM-1's MIDI port first. The page runs the same checks as the command-line installer. It refuses a
package that is not for the instrument connected. The write takes under a minute, and nothing needs to be
installed on the computer.

**From the command line.** You need Python 3 and `pip3 install mido python-rtmidi`. Take the package
`drumtonic-X.Y.fwsc` from [Releases](https://github.com/fc79/drumtonic/releases), or [build it](#build):

```sh
python3 tools/fm1_install.py --info                            # what the FM-1 runs now
python3 tools/fm1_install.py drumtonic-0.9.10.fwsc --yes          # the install
```

The FM-1 then reports itself as `FM-1_987`, and the start-up screen shows the version.

**Back up your saves.** The installer's **Backup** tab saves your kits, patterns, songs, sound library and settings into
one file, and puts a backup file back on the FM-1 (yours, or one a friend sent you; the FM-1 asks first). From the
command line: `fm1_install.py --backup` and `--restore FILE`. See
[the manual](docs/DRUMTONIC.md#backup-and-restore).

**What the first save replaces.** Drumtonic keeps its settings, kits and patterns in the places the FM-1
firmwares share (0xFC000, 0xF4000-0xF9FFF), and kits 9-16 at 0x9F000, so what another firmware kept there is
overwritten. Your backup has
it. Drumtonic does not read other firmwares' projects, kits or samples: it starts from its own factory kits. The installers never write the boot area (0x0-0x3FFF), 0xC0000-0xC1FFF or the unit's key (0xFF000-0xFFFFF).

The whole manual (every page, button and gesture): **[docs/DRUMTONIC.md](docs/DRUMTONIC.md)**.

The cheat sheet, an A4 to keep beside the FM-1 (print it on both sides, flipped on the short edge):
**[white, to print](docs/cheatsheet/drumtonic-cheatsheet-light.pdf)** or
**[black, for a screen](docs/cheatsheet/drumtonic-cheatsheet-dark.pdf)**.

## Build

Linux on x86-64, or macOS or Windows with Docker (Podman works as `docker`). You need Python 3 with Pillow,
JieLi's toolchain and three files of the JieLi AC79 SDK:

```sh
tools/get_toolchain.sh                      # JieLi's clang for the chip, to ~/.jieli/toolchain
git clone --depth 1 --branch AC79NN_SDK_V1.2.1_2023-12-13 \
    https://gitee.com/Jieli-Tech/fw-AC79_AIoT_SDK.git ~/fw-AC79_AIoT_SDK
./build.sh                                  # -> build/drumtonic.fwsc
./build.sh --board fm1 --release 0.9.10        # -> build/drumtonic-0.9.10.fwsc, "0.9.10" on the screen
web/emu/build.sh 0.9.10                        # the Try tab's emulator (Docker) -> build/emu/drumtonic-emu.wasm
python3 tools/make_installer.py build/drumtonic-0.9.10.fwsc -o drumtonic-0.9.10-installer.html
```

The last line writes the browser installer as a single HTML file with the package and the emulator inside. It
works when opened from disk, so you can also share it as a file. The emulator is the same firmware compiled to
WebAssembly with Emscripten, in Emscripten's Docker image on any system (Podman works as `docker` here too).

Without the instrument, the firmware also runs on a computer:

```sh
tests/run_host.sh tests/scripts/drumtonic_fm1_tour.txt    # every page: screens as PNG, the sound as WAV (build/host/)
tools/docs_screens.sh 0.9.10                                  # the screenshots on this page
tools/cheatsheet.sh 0.9.10                                   # the cheat sheet's PDFs (Google Chrome)
tools/emu.sh                                               # this checkout's firmware in the browser's emulator
./build.sh && sh tests/run_tests.sh                        # the whole test suite
```

Where things are: `firmware/src/drumtonic.c` is the entry point. `app_fm1.c` and `ui_fm1.c` are the app, and
`drum.c` is the sound engine. The chip's rules are in [docs/RULES.md](docs/RULES.md), and the platform's own
documentation is in [docs/dinghy/](docs/dinghy/DINGHY.md).

Writing your own firmware for the FM-1? What was learned about the instrument and its CPU while making Drumtonic
(the rules that keep a unit alive, the hardware, the two cores, audio, storage, the mistakes already made, the open
questions) is in **[docs/FM1-DEV-GUIDE.md](docs/FM1-DEV-GUIDE.md)**.

## License and credits

GPL-3.0-only: you may change and share Drumtonic. Whoever gets a firmware built from it gets its source too. If you
pass the installer on, say where the source is.

Drumtonic (the app, the panel, the drum engine, the sequencer, the kits) is by fc79, 2026. It is built on
[Dinghy](docs/dinghy/DINGHY.md) by zvenson, which is built on Felucca's platform: Copyright (C) 2026 Leo
Kuroshita (@kurogedelic), Hügelton Instruments, with SLOOP's changes (isod89). The design of its interface follows
X0X by Charles Vestal, and its effects follow 9W9's. Who made what: [LICENSING.md](LICENSING.md).

"M-VAVE" and "FM-1" belong to their owners. Drumtonic is not made or endorsed by them.
