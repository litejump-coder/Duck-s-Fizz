# Duck's Fizz: how to set up

You need a Windows PC with Cubase, and for VR a Meta Quest or Pico headset that
streams SteamVR from the PC (Virtual Desktop is the easiest way). No soldering and
no programming.

## 1. Download

1. Go to the repository's **Actions** tab on GitHub and open the newest
   **Build Windows downloads** run that has a green tick.
2. Under **Artifacts** at the bottom, click **DucksFizz-Windows**. (You must be signed in to GitHub.)
3. Unzip it somewhere easy to find, for example `Documents\DucksFizz`.

Inside you'll find:

| File | What it is |
|------|------------|
| `Install plugin.bat` | Puts the Cubase plugin where Cubase looks for it |
| `Ducks Fizz Tap.vst3` | The Cubase plugin |
| `DucksFizzOverlay.exe` | The display: VR overlay plus a window on your desktop |
| `Try the demo.bat` | Shows the display with pretend tracks, no Cubase needed |

## 2. Install the Cubase plugin

1. Double-click **Install plugin.bat**. Windows asks for permission: click **Yes**.
2. Start Cubase (or, if it's already open, use **Studio > VST Plug-in Manager** and click **Rescan**).

The plugin is called **Ducks Fizz Tap** and appears under **Analyzer**.

## 3. Put it on your tracks

**On each track you want to see:** add **Ducks Fizz Tap** to the **last insert slot**,
after all the other inserts, so you see the sound after your EQ and effects.
Leave its Role on **Track**.

- The line is drawn in the track's own Cubase colour, preset or custom, and its
  legend shows the track name. Change the colour in Cubase and the line follows.
- In a post-fader slot the line also follows the fader, which is what you hear in the mix.

**On the Stereo Out:** add **Ducks Fizz Tap** to the **last insert slot** of the Stereo Out,
open it and set **Role** to **Stereo Out (master meter)**. This turns on the mastering panel.

The plugin doesn't change your sound at all; it only listens.

## 4. Start the display

Double-click **DucksFizzOverlay.exe**. A window opens showing the display. It says
"Waiting for Cubase" until you press play in a project with the plugin on some tracks.

To try it without Cubase, double-click **Try the demo.bat** instead.

## 5. See it in VR (Quest or Pico)

1. On the PC, run the **Virtual Desktop Streamer**. In the headset, open **Virtual Desktop** and connect.
2. In Virtual Desktop, start **SteamVR** (Games tab).
3. Keep **DucksFizzOverlay.exe** running on the PC. Within a few seconds the display
   appears about a metre in front of you, a little below eye level.
4. Start any SteamVR game or app: the display stays on top of it.

Each track is its own see-through layer, a few centimetres in front of the one behind,
so you see depth when you move your head. The mastering panel is on the right, turned towards you.

Steam Link, Quest Link and Pico's own PC streaming also work, as long as **SteamVR** is running.

## Keys

These work in the display's desktop window. Hold **Ctrl + Alt** to use them from
anywhere, for example while you're in VR or working in Cubase.

| Key | What it does |
|-----|--------------|
| **R** | Put the VR display in front of where you're looking now |
| **Up / Down** | Move the level window up or down 3 dB |
| **Page Up / Page Down** | Zoom the level window: 6 dB (fine detail), 30 dB (standard, the default), 60 dB, 90 dB |
| **Esc** | Close the display |

The level window you choose is remembered next time.

## What you're looking at

- **Spectrum lines:** 20 Hz to 20 kHz across, level up the side. Each line is one track,
  updated 90 times a second. The fine line just above it is a short **peak hold**: it
  stays at the recent highest point for about a third of a second, then falls.
- **Grid:** frequency labels underneath (20, 50, 100, 200, 500, 1k, 2k, 5k, 10k, 20k),
  level labels on the left every 6 dB (every 1 dB in the 6 dB zoom). The labels sit
  outside the plot so the lines never cover them.
- **Mastering panel (Stereo Out):**

| Reading | Good-practice guide |
|---------|---------------------|
| Short-term / integrated loudness (LUFS) | Around -14 LUFS integrated for Spotify, YouTube and Tidal; -16 for Apple Music. Integrated resets when you press play. |
| True peak max (dBTP) | Keep below -1 dBTP so streaming encoders don't clip. |
| Correlation | Above 0 (ideally above +0.3). Below 0 means parts of the mix cancel in mono. |
| Balance (R - L) | Within about ±0.5 dB. |
| Width (side / mid) | Most mixes sit between about -15 and -6 dB. |
| Bass mono (below 120 Hz) | Below -20 dB: keep the low end centred. |
| Tonal tilt | About -3 to -6 dB per octave for a balanced mix (pink noise is -3). |

These are guides, not rules. Trust your ears and your reference tracks.

## If something doesn't work

- **The window says "Waiting for Cubase":** check the plugin is on a track and the track is
  playing audio. Cubase may pause plugins on silent tracks, which is normal.
- **Nothing in VR:** check SteamVR is running (not just the Virtual Desktop desktop view),
  and that DucksFizzOverlay.exe is open. Press **Ctrl + Alt + R** to bring it in front of you.
- **"Already running":** the display is already open; look for its window.
- **Standalone Quest or Pico apps:** the overlay only shows over SteamVR. Headsets don't let
  other apps draw over standalone apps. A standalone headset app is planned as a next step.
