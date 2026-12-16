# Duck's Fizz

**Concept first published: 16 December 2026**
**Author: hope abeacan (GitHub: @litejump-coder)**

Duck's Fizz is a low-cost, buildable kit for a real volumetric ("holographic") display that shows a mix's frequency content in true 3D, live from the DAW. It is aimed at music producers and mix engineers, starting with Steinberg Cubase, and is planned as a small first run of about 50 kits.

This README is a dated public description of the concept and its distinguishing features.

## What it does

1. **Live EQ data from the DAW.** A VST3 plugin inserted around an EQ in Cubase streams spectrum and EQ-curve data to the display at a fast polling rate (target: display refresh in the tens of frames per second or better, with low latency), so the volume updates as the music plays.
2. **A physical volumetric display, not a flat screen or headset.** The image occupies real 3D space (for example a swept-volume / persistence-of-vision LED display or similar low-cost volumetric technique), viewable from around the kit without glasses or VR.
3. **Two layers: before and after EQ.** The pre-EQ signal is shown as a secondary, faded layer and the post-EQ signal as the main layer, so the effect of each EQ move is visible in 3D as it happens.
4. **Mid/side mapped onto the three dimensions.** The axes represent frequency, level and stereo position, with mid content toward the centre and side content toward the outer depth/width, so stereo width per frequency band is visible at a glance.
5. **Mix-helper mode: coloured overlap zones.** An alternate mode takes data from several tracks and shows coloured regions where tracks overlap in frequency and stereo space, along with suggested zones where each element could sit for a well-balanced mix.

## What makes it different

Existing tools cover parts of this, but as of the date above we found none that combine all of it:

- 3D spectrum and "mix in 3D" plugins draw on a computer screen or VR headset, not a physical volumetric display.
- Volumetric and light-field displays (and DIY POV/LED builds) have been used as general music visualizers, but not driven live by DAW EQ data with a pre/post-EQ layer, mid/side mapping and a mix-balancing mode.

The novel combination is: **cheap kit-built volumetric display + live, fast-polled DAW EQ data + pre/post-EQ layering + mid/side spatial mapping + a coloured overlap / mix-placement helper.**

## Update: 16 December 2026, software features

The first software for Duck's Fizz is being built in this repository. Features added to the concept on this date:

6. **Per-track Cubase colours.** A small tap plugin ("Duck's Fizz Tap") goes in the last insert slot of each track, so it measures the sound after all of that track's inserts. It reads the track's name and its exact colour from Cubase (preset or custom), and each track's spectrum line is drawn in that colour.
7. **Stereo Out mastering meter.** The same plugin, set to "Stereo Out", goes in the last insert slot of the Stereo Out. It shows loudness (momentary, short-term and integrated LUFS, ITU-R BS.1770 / EBU R128), 4x oversampled true peak, left/right balance, phase correlation, side-to-mid ratio and a bass-mono check below 120 Hz, against common mastering targets.
8. **Pencil-sharp lines with a short peak hold.** 4096-point FFTs at 90 frames per second, folded into 240 log-spaced bands that keep the loudest bin in each band, so narrow peaks stay sharp. A brief peak hold marks recent maxima.
9. **Frequency grid.** Labelled log-frequency grid (20 Hz to 20 kHz) and level grid, placed so the labels never cover the lines.
10. **VR overlay.** A SteamVR overlay draws each track as its own layer stacked in depth, on top of any VR app, including when the headset streams from the PC through Virtual Desktop (Meta Quest and Pico).

Per-instrument colour comes from one tap per track rather than from AI stem separation, which is too slow and blurry for live, sharp lines. Separation of a finished mix may be added later as an optional extra.

## Status

Software in progress: see `plugin/` (VST3 tap) and `overlay/` (SteamVR overlay). Setup steps are in `docs/setup.md`. Hardware design to follow.

## Licence

All rights reserved for now. A licence will be chosen before code or hardware files are published.
