# Mz106

**A Juno-106 for your DAW.** Mz106 is a VST3 instrument (and an Audio Unit on the Mac, an
LV2 on Linux), and a standalone app, that emulates the Roland Juno-106 of 1984. Six voices
of warm, simple, endlessly useful polysynth - the pads, stabs, basses and chorus wash of a
generation of records.

![The Mz106 panel: the LFO, DCO, HPF, VCF, VCA and ENV sections along the top; the bender, performance, chorus, patch buttons and additions below; a keyboard along the bottom](docs/screenshot.png)

Mz106 models the 106's circuit and its CPU:

- **DCOs.** Each voice's sawtooth is reset by a counter dividing an 8 MHz clock, so its pitch
  is a crystal's and never drifts. The pulse comes from a comparator on the ramp, with PWM by
  hand or by the LFO. The sub oscillator is a flip-flop an octave down, locked to the saw.
  Every edge is band-limited.
- **The 80017A filter.** Four OTA stages for 24 dB an octave, saturating as the chip does.
  Its resonance has no bass compensation, so the bottom thins as resonance rises, as on a
  106, and it whistles on its own at the top.
- **The CPU.** The envelopes and LFO are software on a 106. The CPU works them out a few
  hundred times a second and holds each value, and reads every slider with seven bits. So
  fast sweeps step slightly, the 106's faint zipper, and that's modelled.
- **The chorus.** Two bucket-brigade delays swept in opposite directions, I slow and II
  faster. They're filtered before and after the chips as on the board, and they hiss as the
  106's famously does.
- **The rest of the panel.** The four-position HPF, with its bass boost at 0. VCA by envelope
  or gate. Envelope polarity. KYBD tracking. The bender's DCO, VCF and LFO amounts. POLY 1
  and POLY 2 key assignment. TRANSPOSE and HOLD.
- **One machine's voices.** The six voices differ slightly in cutoff, level and envelope
  time, as six hand-trimmed chips do.

Two controls are additions, coloured violet: **HISS** turns the chorus noise down, and
**SPREAD** makes the voices more alike. At 100% each is the machine's.

## Patches

128 original patches, programmed for Mz106, in the 106's own layout: groups A and B, banks 1
to 8, patches 1 to 8. None is Roland's.
- **Group A:** basses, brass, strings, pads, keys and organs, leads, plucks and bells, and
  effects.
- **Group B:** more basses, poly synths, pads, strings and choirs, leads, sequences and
  plucks, percussion, and textures.

Pick a patch with GROUP, BANK and NUMBER, as on the hardware, or from your DAW's program
list. Every slider then edits from there, and **WRITE** puts the panel into a slot.

**Real Juno-106 patches.** LOAD .SYX reads the 106's own patch dumps: a whole bank, or one
patch onto the panel. That covers Roland's factory patches and the many banks shared online.
SAVE .SYX writes the memory, or the panel's patch, in the same format, which a real 106 loads.
Patch dumps and slider moves sent over MIDI from a 106 arrive too.

## Installing

Download from the [releases page](https://github.com/simozzer/Mz106/releases):
- **Windows:** `Mz106-<version>-win64-Setup.exe` installs the VST3, the standalone app, or
  both. The installer isn't code-signed, so choose *More info → Run anyway* if Windows warns.
- **macOS (beta):** unzip `Mz106-<version>-macOS-beta.zip`. Then in Terminal type `bash `,
  drag `install.sh` from the unzipped folder in, and press Return.
- **Linux (beta):** `Mz106-<version>-linux-x86_64-beta.tar.gz` for PCs. For a **Raspberry Pi
  5** on 64-bit Raspberry Pi OS (Bookworm or later), take
  `Mz106-<version>-linux-arm64-beta.tar.gz` instead. Unpack it and run `bash install.sh` in
  it.

## Building

Needs Visual Studio 2022+ with *Desktop development with C++*, and JUCE beside this
repository (`..\JUCE`).

    .\build.ps1                 engine checks, then the VST3 and the standalone
    .\build.ps1 -NoPlugin       engine checks only
    .\build.ps1 -Wav out        and a WAV preview of every factory patch into out\
    .\build.ps1 -Release        and the release downloads into dist\

There are two checks, and neither links JUCE:
- **EngineCheck** holds the engine to pitch, the six voices, HOLD, the chorus, stability and
  the patch format.
- **BankCheck** plays all 128 patches.

## Not yet checked against hardware

The behaviour follows the 106's circuit and Roland's specification. Several numbers within it
are reasoned rather than measured on a real 106:
- the CPU's tick;
- the HPF's corners;
- the slider laws for cutoff, envelope and LFO depth;
- the chorus's delays, taken from published analyses;
- the level of its hiss.

Each is a named constant, ready for a recording of a real one.

## Licence

Created by Simon Moscrop. Mz106 is free software under the GNU Affero General Public License
v3; see [LICENSE](LICENSE). Built with [JUCE](https://juce.com).

Mz106 is an independent project and is not affiliated with Roland. Juno-106 is a trademark of
Roland Corporation.

ALG SOFTWARE® is a registered trademark of Simon Moscrop.
