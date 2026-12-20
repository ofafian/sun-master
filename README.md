<p align="center"><img src="docs/img/icon.png" width="140" alt="SunMaster Match"></p>
<p align="center"><b>English</b> · <a href="README.fr.md">Français</a> · <a href="README.es.md">Español</a></p>

<h1 align="center">SunMaster Match</h1>
<p align="center"><b>Reference-matching mastering plugin</b><br>
Pick a reference track and shape your mix to the same frequency signature.</p>

<p align="center">
<a href="https://github.com/ofafian/sun-master/releases/latest"><b>⬇ Download: Windows, Mac and Linux</b></a> ·
<a href="https://github.com/ofafian/sun-master/releases">All versions</a>
</p>

![SunMaster Match](docs/img/01-overview.png)

## What is it

SunMaster Match is a mastering plugin (VST3, AU and standalone app) for Windows, Mac and Linux. It measures the average spectrum of a track you like, listens to your mix, and builds the EQ that closes the gap between them.

- **Reference matching**: load an MP3, WAV, FLAC, OGG or AIFF (M4A/AAC on Mac and Windows) and get its frequency balance.
- **Learn your mix**: press Learn, play the loudest part of your song, and the plugin captures its spectrum.
- **See it before you hear it**: live spectrum, your project, the reference, the predicted result and a **match score**.
- **Tonal balance**: seven zones from Sub to Air show how many dB each one moves.
- **Linear or minimum phase**: linear phase keeps your stereo image untouched (latency is reported to your DAW); minimum phase adds none.
- **Your own bands**: add up to eight bell bands on top of the automatic match, right on the curve.
- **Safe limits**: choose how much to correct, cap boost and cut, and set the frequency range. Matching never changes the overall level.
- **A/B in one click**: the MATCH switch bypasses everything while keeping latency constant.
- Everything is saved with your project: the reference signature, the learned spectrum and your bands.

## Install

Download the latest version from the **[Releases](https://github.com/ofafian/sun-master/releases/latest)** page (no GitHub account needed):

| System | File | How to install |
|---|---|---|
| **Windows** | `SunMaster-Match-…-windows-x64.zip` | Copy the `SunMaster Match.vst3` folder to `C:\Program Files\Common Files\VST3`, then rescan plugins in your DAW. The standalone app is `SunMaster Match.exe`. |
| **Mac** | `SunMaster-Match-…-macos-universal.dmg` | Drag the `.vst3` to `/Library/Audio/Plug-Ins/VST3` and the `.component` to `/Library/Audio/Plug-Ins/Components`. The first time: right-click → **Open** (the build is not yet notarised by Apple). |
| **Linux** | `SunMaster-Match-…-linux-x64.zip` | Copy `SunMaster Match.vst3` to `~/.vst3`, then rescan plugins in your DAW. The standalone app needs ALSA or JACK. |

Each download also contains an `INSTALL.txt`. AAX for Pro Tools is not included: build it from source with the Avid SDK (see below).

## Getting started

### 1. Load a reference
Drag any audio file onto the window, or click the **REFERENCE** box. The plugin analyses it in a few seconds.

![Drop a reference](docs/img/02-drop-reference.png)

### 2. Learn your mix
Put the plugin on the master bus and press **Learn**. Play the loudest, most representative part of your song: 20 to 30 seconds is plenty. The bar under the button fills as the analysis grows. Press **Reset** to start over.

![Reference loaded, waiting for Learn](docs/img/03-reference-loaded.png)

### 3. Read the result
- **Cyan** is your project, **amber** is the reference and the **dashed line** is where your mix ends up after the EQ. The **match score** shows how close the shapes are, before and after.
- Hover the graph to read the frequency and the level of each curve. The mouse wheel changes the vertical scale.
- Seven tiles show the correction by zone:

![Tonal balance](docs/img/06-balance.png)

### 4. Tune the match

![Controls](docs/img/07-controls.png)

| Control | What it does |
|---|---|
| **Amount** | How much of the difference is corrected, 0–100 %. |
| **Smoothing** | Smooths the correction curve, from 0.05 to 1 octave. Smoother sounds more musical. |
| **Max boost / Max cut** | Caps the correction, 0–18 dB each. The dashed guides in the EQ panel show the caps. |
| **Low / High limit** | Frequency range where matching happens. Drag the amber lines on the spectrum, or turn the knobs. MP3 references are often low-passed near 16 kHz: lower the High limit. |
| **Gain** | Output gain, ±12 dB. |
| **Phase** | **Linear**: no phase distortion, about 46 ms latency at 44.1 kHz, reported to the host. **Minimum**: zero latency. |
| **MATCH** | Switch the whole plugin on and off to compare. |

### 5. Add your own bands
The **EQ CURVE** panel shows only the correction, on its own dB scale and aligned with the spectrum above. Edit it:

- **Double-click** an empty spot: adds a bell band (up to eight).
- **Drag** a band: moves it in frequency and gain (±12 dB).
- **Mouse wheel** over a band: makes it wider or narrower.
- **Double-click** a band: removes it. **Clear edits** removes them all.

The grey dotted line is the automatic match without your bands.

![Manual bands](docs/img/04-manual-bands.png)

The window is resizable:

![Small window](docs/img/05-small-window.png)

## FAQ

**I loaded a reference and nothing changes.** The plugin needs both sides: a reference and your project. Press **Learn** and play your song. Check that **MATCH** is on.

**The highs sound dull after matching an MP3.** MP3 files are often cut near 16 kHz, so the plugin tries to cut yours too. Lower **High limit** to about 15 kHz.

**Does it change the loudness?** No: the correction is level-normalised. Use **Gain** if you want to compensate.

**Why does my DAW report latency?** Linear phase needs it (2048 samples). Switch **Phase** to Minimum for zero latency.

**Mac says the plugin cannot be opened.** The build is not notarised yet. Right-click the app and choose **Open**, or run `xattr -dr com.apple.quarantine` on the plugin files.

**Does it work with AAX (Pro Tools)?** Not in the downloads. You can build it from source with the Avid AAX SDK and `-DAAX_SDK_PATH=…`; check the SDK terms and sign with PACE.

## Build from source

You need CMake 3.22 or later and a C++17 compiler. JUCE 8 is downloaded automatically.

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build     # DSP tests and a full-plugin integration test
```

On Linux install: `libasound2-dev libfreetype-dev libfontconfig1-dev libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxext-dev libgl1-mesa-dev`.

- Only the DSP and its tests: `-DSUNMASTER_BUILD_PLUGIN=OFF`.
- AAX: `-DAAX_SDK_PATH=/path/to/AAX_SDK`.
- Screenshots without a DAW: `build/sunmaster_render_ui_artefacts/Release/sunmaster_render_ui <folder> [scale]`.

The DSP lives in `Source/Core` and does not depend on JUCE; the plugin shell and interface are in `Source/Plugin`.

## Releases and website

`site/` is the product page (English by default, also Français and Español). Pushing a tag publishes everything:

```bash
git tag v1.0.0 && git push origin v1.0.0
```

GitHub Actions then builds and tests on Windows, macOS (universal) and Linux, packages the downloads (`packaging/package.sh`), creates the GitHub Release and deploys the page to Netlify with that version's links. Changes to `site/` on `main` redeploy the page without a release (`.github/workflows/site.yml`); `scripts/build-site.sh` builds `dist-site/` and `sunmaster-site.zip` locally, ready to drag onto Netlify.

One-time setup: create a Netlify site and add the repository secrets `NETLIFY_AUTH_TOKEN` and `NETLIFY_SITE_ID`. Without them the deploy step is skipped.

## License

SunMaster Match is free software under the **GNU AGPL v3 or later** (see `LICENSE` and `NOTICE`). You can use, study, modify and redistribute it for free. If you distribute a modified version, you must offer its source code under the same license.

It is built with [JUCE](https://juce.com), used under its AGPLv3 license, which is why the whole plugin is AGPLv3. A closed-source version would need a commercial JUCE license.
