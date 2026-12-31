# Squeezer

A WCLAP port of [Squeezer](https://github.com/mzuther/Squeezer) by Martin Zuther (GPL-3.0-or-later, version 2.5.4, the latest release). It is
not an official build.

Two bundles, as the author ships a stereo and a mono plugin, both with a side chain input: `squeezer` and `squeezer-mono`. The variants
"no side-chain" exist for VST2 hosts and are left out: the input is only used when "External" is on.

Build: `scripts/build-port.sh ../squeezer squeezer` (or `squeezer-mono`) in `circuit-forge`. The original has a Projucer file and premake,
`wclap/CMakeLists.txt` stands for them here. No submodules are needed.

## What works

`check-port.sh` passes. Tried by script in the kit's test page, in Chromium, WebKit and Firefox: every knob with its switch between presets and
continuous values, every button, the meters, the windows for skins, settings and about, automation from the host, saving and loading a
state with the editor open, reopening, everything also while the host has paused the audio.

The sound is identical to the bit with the unchanged original, built with JUCE 6.0.8 (the oldest with CMake; the original has 5.4.7), in 187
settings of each variant: every parameter, 44.1 to 192 kHz, blocks of 1 to 1000 and of changing size, parameters that change while it plays,
with a side chain signal. `module.wasm` differs from that by 4e-7 at most (-108 dB), as its maths functions are others.

## What was changed

- The parameters are objects of their own, as JUCE 8 asks for. Their order, names, values and the state are the original's.
- The original allocated memory 8 times per block and about 6 times per parameter change on the audio thread, mostly for messages to its
  editor. The buffers are made once now, and the editor asks for changes and levels 30 times a second.
- One input sample that was no number or infinite silenced the original for good, even in the dithering at its end. It recovers now.
- The dithering's error feedback (`Source/frut/dsp/error_feedback.h`) and the meters' ballistics (`Source/meter_ballistics.h`) are written anew
  from a specification, as the original's came from the internet without a licence.
- Switched to bypass, the output meter read past its buffer in blocks longer than 50 ms.
- When a value moves to the nearest preset because its switch was pressed, the sound follows without an open editor, too, and the host is told.
- The list of skins is read without a thread, and the window "About" is made to fit into the page.
- The skin lies in the page. Skins of your own can't be added.

## As in the original

- Below 44.1 kHz and above 192 kHz it stays silent on purpose.
- In mono with a stereo link of 100 % (the default) the detector gets half the level, as the second channel doesn't exist.
- The dithering at the end does nothing: the undithered value is returned.
- The feedback design with a ratio below 1:1 can become extremely loud (above +100 dB): it amplifies its own output.
- Changes of a parameter aren't smoothed.
- The window "Settings" copies its text to the clipboard when it opens.

Not tested: the page in a native host, long sessions, touch.
