# universal-tuner-pedal

Keep the guitar in E standard and play in any lower standard or drop tuning, from an ordinary
guitar jack. Proof of concept as a DAW plugin, ahead of a hardware pedal.

## Install the plugin

Download from `downloads/` and unzip.

| | Copy `UniversalTuner.vst3` (the whole folder) to |
| --- | --- |
| Windows | `C:\Program Files\Common Files\VST3\` |
| Linux | `~/.vst3/` |

**Ableton Live** (10.1 or newer): Settings > Plug-Ins, turn on *Use VST3 System Folders*, rescan.
**Ardour** (free, open source, Windows and Linux): Window > Plugin Manager, scan VST3.
A CLAP version is included for DAWs that prefer it.

1. In the DAW's audio settings choose the Focusrite (on Windows, its ASIO driver), 48 kHz, buffer 64 or 128.
2. Turn **off** direct monitoring on the Focusrite, or you will hear the unshifted guitar too.
3. Put Universal Tuner **first** on the track, before any amp or distortion.
4. Turn on input monitoring for the track and pick a tuning.

No DAW handy? Open `web/pedal.html` in Chrome.

## How drop tunings work from one jack

A drop tuning moves only the low string, but a jack carries all strings mixed. The plugin
works out which notes are sounding, pulls the low string's harmonics out, and shifts them two
semitones further than the rest.

Known limits:

- **Low string, fret 5 and up, single notes:** the same pitches exist on the A string, so these are
  *not* dropped. One-finger chords are recognised up to fret 10.
- **One-finger fourths or bars on the A and D strings** look like low-string chords and get dropped.
- **Jumping between the low string and other strings:** the first 35 ms or so of the new note can
  sound at the old shift before it corrects.
- **E-standard power chord shapes and full open chords** in drop tunings are rougher than one-finger chords.
- In standard tunings, wide chords get rougher the lower you go. Single notes and power chords stay clean.

## Code

- `dsp/`: the engine. Plain C++ headers, no memory allocation.
- `plugin/`: VST3 and CLAP wrapper, using [DPF](https://github.com/DISTRHO/DPF). Build with `plugin/build.sh`.
- `bench/run.py`: scores the engine against the same synthetic guitar really tuned down
  (`pip install numpy`, needs `g++`). `bench/memcheck.cpp` runs it under the memory checker.
- `web/`: browser version. Edit `pedal.src.html`, then run `web/build.sh`.
