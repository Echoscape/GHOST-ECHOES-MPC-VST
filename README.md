![Ghost Echoes](docs/img/banner.png)

# Ghost Echoes — by ECHOSCAPE

**16 tempo-synced delays, from clean to chaotic, for MPC standalone, Windows and Linux.** Tap an effect, turn up
Mix, done. Or switch to **Link** and chain any of the 16 into your own delay chain. 33 factory presets.

Built with the Akai MPC Plugin SDK: original DSP and an original glitchy, vaporwave-style touchscreen.

## Download

**[Ghost Echoes 1.1.0 (zip)](releases/Ghost_Echoes_1.1.0.zip)**: all three formats, the artwork and the preset list.

| Format | File | For |
|---|---|---|
| MPC standalone | `MPC/ECHOSCAPE - VST - Ghost Echoes/` | MPC Live III, Live II, One, X, Key 37/61, Force… (arm32 + arm64) |
| Windows VST2 | `Windows VST2/Ghost Echoes.dll` | 64-bit Windows 10/11 hosts (Ableton Live, FL Studio, Reaper, MPC software…) |
| Linux CLAP | `Linux CLAP/Ghost Echoes.clap` | 64-bit Linux CLAP hosts (Bitwig, Reaper…) |

The MPC version has the touchscreen shown below. The Windows and Linux versions run the same sound engine and presets,
but have **no custom window**: your host shows its own controls for the parameters.

![The PICK page: 16 effect tiles and the Mix dial](docs/img/ghost-echoes.png)

![The CHAIN page: all 16 amounts at once, laid out like the Q-Links](docs/img/ghost-echoes-chain.png)

🔊 **Listen:** [demo (MP3)](docs/audio/ghost-echoes-demo.mp3)

## How it works

- **PICK page:** tap an effect tile, then turn up **Mix** (the big dial).
- **Link mode:** tap **LINK** and every effect whose own amount is above 0% runs, chained in tile order (01 → 16). In
  Link mode the big dial edits the amount of whichever tile you tap, and a small LINK badge marks each tile in the chain.
- **CHAIN page** (second function key): all 16 amounts at once, laid out like the 4 × 4 Q-Links. A tile lights up when its
  effect is in the chain.
- **Q-Links:** on PICK, the top row is Effect, Mix, Mode and Output, with Speed and Feedback on the second row. On
  CHAIN, each Q-Link turns the effect tile next to it.
- **Speed** is the note value (1/32 to 1/2, with dotted and triplet values) and follows the MPC's tempo. **Feedback**
  sets how many repeats; even 100% can't run away (a soft limiter sits in the loop).
- Every effect is completely dry at 0%, and echoes keep ringing out after you switch effect or turn the mix down.

## Effects

| # | Effect | What it does |
|---|---|---|
| 01 | Clean | straight stereo delay |
| 02 | Ping Pong | bounces left and right |
| 03 | Tape | wow, saturation and darkening repeats |
| 04 | Lofi | band-limited, crushed repeats |
| 05 | Dark | each repeat gets darker |
| 06 | Filter Sweep | repeats through a 2-bar sweeping band-pass |
| 07 | Pitch Up | each repeat climbs a fifth |
| 08 | Pitch Down | each repeat drops an octave |
| 09 | Reverse | backwards echoes |
| 10 | Distort | repeats get dirtier |
| 11 | Rota | echoes spin around the stereo field |
| 12 | Vibrato | warbling, seasick repeats |
| 13 | Split | left straight, right dotted |
| 14 | Ducked | echoes hide while you play and appear in the gaps |
| 15 | Glitch | repeats jump around the buffer every 16th |
| 16 | Ghost | smeared, diffused, ghostly repeats |

## Presets

33 built-in presets, the same in every format: 20 single-effect starting points and 13 Link chains (Hyperpop Vox
Throw, Slushwave Haze, PlugnB Float, Future R&B Silk, K-pop Hook Echo, Mall Memories, Chiptune Arp Echo, 8-Bit Dungeon,
Digicore Shatter, Dream Cascade…). Full list: [PRESETS.md](PRESETS.md).

- **MPC:** the plugin's preset selector.
- **Windows VST2:** the host's program / preset list.
- **Linux CLAP:** the **Preset** parameter, and the host's preset browser where it supports CLAP preset discovery (e.g. Bitwig).

## Install

**MPC standalone**
1. Copy the folder `ECHOSCAPE - VST - Ghost Echoes` into a folder called `VST2 Plugins` on your MPC's SD card or USB drive.
2. Needs **MPC OS 3.10.1 or later** with external plugins on: Preferences → Enhancements (Beta) → Enable Enhancements
   and External Plugin Support. Then restart the MPC.

**Windows (VST2)**: copy `Ghost Echoes.dll` into your VST2 plugin folder (for example `C:\Program Files\VSTPlugins`,
or whichever folder your host scans) and rescan plugins in your host. 64-bit hosts only.

**Linux (CLAP)**: copy `Ghost Echoes.clap` into `~/.clap/` (or `/usr/lib/clap/` for all users) and rescan plugins.

## Build

**MPC**

1. Copy this repo's folder into the SDK's `plugins/` as `plugins/Ghost Echoes`, then in the SDK folder run
   `python tools/build.py "plugins/Ghost Echoes"` (the default zig toolchain downloads itself; `--toolchain docker` also works).
2. The output folder `ECHOSCAPE - VST - Ghost Echoes` appears in `plugins/Ghost Echoes/build/`.

**Windows VST2 and Linux CLAP**: `ports/build_ports.sh <SDK folder> <CLAP headers folder>` builds both with zig into
`dist/` (CLAP headers: `git clone https://github.com/free-audio/clap`). The CLAP port is `ports/clap/mpc_clap.h`, a small
MIT-licensed wrapper that runs any MPC SDK plugin as a CLAP; the VST2 build is the SDK's own code compiled for Windows.

### Browser tile

![Instruments-browser tile](art/tile.png)

The 270 × 110 tile for the MPC's browser is `skins/browser_images/soundsmode.png`; the build copies `skins/` into
`Plugin Skins/`, so it ships with every build. The MPC only opens a plugin from its tile when the plugin folder has a
preset in `Presets/`.

## Files

- `src/` – plugin code (`GhostEchoes.cpp`; `GhostEchoesPresets.h` the factory presets; `FxGrid.h` the shared
  one-knob engine, `FxKit.h` the shared DSP blocks).
- `ports/` – the Windows / Linux build script and the CLAP wrapper.
- `releases/` – the release zips.
- `skins/` – the touchscreen (TUI.json, Q-Links.json, PNGs), copied as-is by build.py.
- `docs/img/` – screenshots (`ghost-echoes.png` is the 1280 × 628 catalog screenshot), the banner and the GitHub
  social-preview card. `art/tile.png` is the browser tile.
- `tools/art/` – `vapor.py` draws the touchscreen; `gen_art.py` draws the tile, banner and social card from it:
  `python3 tools/art/gen_art.py out docs/img/ghost-echoes.png` (needs Pillow and the Anton, Montserrat and Noto Sans
  CJK fonts).
- `catalog/ghost-echoes.json` – a draft entry for the [Open MPC catalog](https://open-mpc.github.io).

## Changes

**1.1.0**
- 33 factory presets.
- Windows VST2 and Linux CLAP versions.
- Follows the host's sample rate (48 / 96 kHz on desktop) instead of assuming the MPC's 44.1 kHz; on the MPC it sounds
  exactly as before.

**1.0.0** – first release.

## Support ECHOSCAPE

If you enjoy this, you can support ECHOSCAPE and find more music and plugins here:

- **Bandcamp:** [thumper1.bandcamp.com](https://thumper1.bandcamp.com/)
- **Ko-fi:** [ko-fi.com/jamiestarrmusic](https://ko-fi.com/jamiestarrmusic)

## License

MIT, see [LICENSE](LICENSE). © 2026 ECHOSCAPE.
