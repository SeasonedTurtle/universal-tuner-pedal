# universal-tuner-pedal

Keep the guitar in E standard and play in any lower standard or drop tuning.

**Try it:** download `web/pedal.html`, open it in Chrome, press *Play a demo riff*, or plug in
through an audio interface and press *Play my guitar*.

## What works with which pickup

| Going into the pedal | Standard tunings | Drop tunings |
| --- | --- | --- |
| Normal guitar jack | Low E, single notes and power chords are clean. Wide chords (one-finger bars, open chords) are rougher the lower you go. | Not possible cleanly. Plays the standard tuning with the same low note instead. |
| Low E split from the other five strings | As above, with a cleaner low E | Yes. Full open chords are still rough in the lower tunings. |
| Six separate strings (hex pickup) | Yes, all chords | Yes, all chords |

A normal jack mixes the strings, and a drop tuning moves only one of them. Many harmonics of
the low E sit almost on top of the other strings' harmonics. In our test, even a separator
that was told the exact notes isolated the low string by only about 1 to 10 dB.

## Why the low E is not muddy

- The input never goes below E2, so audio can be cut on whole 12 ms string cycles however low the output is.
- Each pick attack jumps straight to the newest audio, so fast chugs are not smeared or doubled.
- Shifting drags the pickup's treble peak down with the notes. A filter puts it back.

Put the pedal **before** any distortion.

## Code

- `dsp/`: the pedal itself. Plain C++ headers with no memory allocation.
- `bench/run.py`: scores it against the same synthetic guitar really tuned down (`pip install numpy`, needs `g++`).
- `web/`: the browser version. Edit `pedal.src.html`, then run `web/build.sh`.
