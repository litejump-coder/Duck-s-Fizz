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

## Status

Concept stage. Hardware design, plugin and protocol to follow in this repository.

## Licence

All rights reserved for now. A licence will be chosen before code or hardware files are published.

## Update: 16 December 2026, VR companion

Alongside the physical display, Duck's Fizz now also has a companion view for VR headsets (PC VR, including Meta Quest and Pico through Virtual Desktop). It floats over whatever else is running in the headset.

- Every Cubase track gets its own line in that track's exact Cubase colour, with a short peak hold. The Stereo Out has a mastering meter.
- The EQ is shown as a 3D box. Each track has its own parallel lane, so from the front it looks like a normal EQ and from the side you can see every track separately. Other views put stereo width or recent time in the depth.
- It's also a working EQ. You can grab a point on a track's curve in 3D and move it to change that track's EQ in Cubase.
- "The carve": the sound before and after the EQ is drawn together, and the space between them is lit cool where you've cut and warm where you've boosted. It stretches back over the last few seconds, so you can see the shape of your EQ moves over time.

The physical volumetric display is still the main goal. The software is private and not published here.
