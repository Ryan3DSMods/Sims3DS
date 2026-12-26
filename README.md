# Sims3DS — The Sims (2000) on the Nintendo 3DS

Play **The Sims Complete Collection**, the base game and all 7 expansion packs, on your 3DS, New 3DS or 2DS. It runs on the
console itself, no PC needed while you play.

By Ryan · [YouTube: Ryan3DSMods](https://www.youtube.com/@Ryan3DSMods) · [TikTok: @ryan3dsmods](https://www.tiktok.com/@ryan3dsmods)

<p align="center"><a href="https://ryan3dsmods.github.io/Sims3DS/"><img src="docs/images/open-web-builder.svg" width="420" alt="Open the web builder: puts The Sims on your 3DS SD card"></a></p>

**New here?** The [web builder](https://ryan3dsmods.github.io/Sims3DS/) is the easiest way to install the game. It is a web page: you pick your own copy of
The Sims and your SD card, and it does the rest. Nothing to install on your computer, and your game is never uploaded.

| I want to... | Go to |
|---|---|
| **install the game** | [Install in 4 steps](#install-in-4-steps) |
| **update the game** | [Update page](https://ryan3dsmods.github.io/Sims3DS/#update) |
| **add mods** | [Mods and custom content](docs/MODS.md) |
| **solve a problem** | [Troubleshooting](docs/TROUBLESHOOTING.md) |
| see what it can do | [Top features](#top-features) and [screenshots](#screenshots) |

> **No game files are included.** You need your own copy of The Sims Complete Collection. This is an unofficial fan project,
> not affiliated with Electronic Arts or Maxis. See [Legal](#legal).

## What you need

- **A 3DS or 2DS with custom firmware** (Luma3DS and FBI). Don't have that yet? Follow <https://3ds.hacks.guide> first.
  A New 3DS, New 3DS XL or New 2DS XL is best; on a regular 3DS, 3DS XL or 2DS the game is [slower](#supported-consoles).
- **Your own The Sims Complete Collection:** images of your 4 discs, or the game installed on a PC.
- **An SD card with about 3.2 GB free**, and a computer to put it in.
- **Chrome or Edge** on that computer. Another browser works too, but gives you one large zip to unpack onto the card.

## Install in 4 steps

1. **Put your 3DS's SD card in your computer** (turn the 3DS off first) and open the **[web builder](https://ryan3dsmods.github.io/Sims3DS/)**.
2. **Choose** which 3DS you have, your copy of the game, and your SD card.
3. **Press *Build my SD card*** and keep the page open. It takes about 3 to 10 minutes.
4. **Put the card back in your 3DS and install the game:** open **FBI** → *SD* → `cia` → the `.cia` file in it →
   *Install CIA*. Then start **Sims Complete Collection** from the HOME Menu.

The very first start takes 1–2 minutes, because the game prepares your saves. After that it starts in seconds.

Something went wrong? See [FAQ / troubleshooting](#faq--troubleshooting).

### Without the web builder

<details>
<summary>Use the download and a script instead (Windows, Mac or Linux)</summary>

You also need [Python 3](https://www.python.org/downloads/).

1. **Download** the latest `Sims3DS-<version>.zip` from the
   [Releases page](https://github.com/Ryan3DSMods/Sims3DS/releases/latest) and unzip it.
2. **Get your game files:** open the `extractor` folder and double-click **`extract.command`** (Mac) or
   **`extract.bat`** (Windows) — on Linux run `extract.sh`. When it asks, drag in the folder with **your own** game:
   either your installed The Sims folder (e.g. `C:\Program Files (x86)\Maxis\The Sims`) or a folder with images of
   your own four discs. It fills the `3ds/sims` folder of the unzipped download with the game data (10–30 minutes).
3. **Copy to the SD card:** copy the `3ds` and `cia` folders from the unzipped download to the root of your SD card.
4. **Install and play:** on the 3DS open **FBI** → *SD* → `cia` → `sims.cia` (New 3DS family) or
   `sims-old3ds.cia` (3DS, 3DS XL, 2DS) → *Install CIA*. Start **Sims Complete Collection** from the HOME Menu.

Disc images only: the extractor also needs **unshield** — on a Mac it offers to install it for you (with
[Homebrew](https://brew.sh)); on Windows it is easiest to install the game from your discs and pick the installed
folder. If ffmpeg is installed, the EA intro video is converted too; otherwise the game simply skips it.

</details>

## Screenshots

| Live mode | Create-A-Sim | Neighbourhood |
|---|---|---|
| ![Live mode: a Sim's pie menu at the fridge, with the needs panel on the bottom screen](docs/screenshots/live-mode.jpg) | ![Create-A-Sim with personality, head and body on the bottom screen](docs/screenshots/create-a-sim.jpg) | ![The neighbourhood: family info on top, the map on the touch screen](docs/screenshots/neighbourhood.jpg) |

| On a New 3DS: loading screen | On a New 3DS: neighbourhood |
|---|---|
| ![The loading screen on a New 3DS](docs/screenshots/console-loading.jpg) | ![The neighbourhood on a New 3DS](docs/screenshots/console-neighbourhood.jpg) |

## Update to a new version

You don't need to set up the game again: only the app is replaced, your game files and saves stay.

- **In the game (from 1.1 on):** with Wi-Fi on, the game says at the start when there is a new version. Choose
  *Download now* or *Later*. To turn this off: Options → Play Options → *Look for updates*.
- **Without a computer:** open the [Sims3DS page](https://ryan3dsmods.github.io/Sims3DS/#update) (*Update the game*) on your phone or PC,
  then on the 3DS **FBI** → *Remote Install* → *Scan QR Code*.
- **With the SD card in your computer:** open the same page in Chrome or Edge, press the button and pick the card. It backs
  up your saves and puts the new version on; then install `cia/sims.cia` with FBI.

## Controls

| Button | What it does |
|---|---|
| **Stylus** (bottom screen) | tap a Sim or object for its menu, drag to scroll, use the panels |
| **Circle pad** + **A** | move the pointer on the top screen and click |
| **B** | close a menu / cancel |
| **L / R** | rotate the view |
| **D-pad up / down** | zoom in / out |
| **D-pad left / right** | previous / next Sim |
| **X** | pause / resume |
| **ZL / ZR** | floor down / up |
| **SELECT** | walls cut-away / down / up |
| **START** | menu (neighbourhood, quit, ...) |
| **Hold L + R, press SELECT** | cheat console ([cheats](docs/CHEATS.md)) |

All controls: [src/app/README.md](src/app/README.md#controls).

## Top features

- **The whole Complete Collection**: the base game plus all 7 expansion packs — Livin' Large, House Party, Hot Date,
  Vacation, Unleashed, Superstar and Makin' Magic.
- **Every place to visit**: all neighbourhoods, plus trips by phone or cab to Downtown, Vacation Island, Old Town,
  Studio Town and Magic Town and back home.
- **The real game, not a remake**: your Sims follow the original game's own scripts, so needs, moods, jobs, skills,
  friendships, pets, careers and even kitchen fires work as they did on the PC.
- **Create-A-Sim and Create-A-Family**: heads, bodies, outfits, personality and zodiac sign, adults and children.
- **Live, Buy and Build mode**: pie menus, the action queue and the game's own catalogues; walls, floors, wallpaper,
  doors, windows, pools, roofs and terrain.
- **Made for two screens**: the house on the top screen; a touch view of the lot, the menus, needs and catalogue on
  the bottom screen. Play with the stylus or the circle pad and buttons.
- **Original sound**: the game's music, radio stations, sound effects and the classic purchase "ka-ching", read from
  your own copy.
- **The little details**: the EA intro (if ffmpeg was installed when you ran the extractor), the loading screen with its "Reticulating Splines" messages, the family
  info on the neighbourhood map, Sims with 3D bodies, and three zoom levels with four rotations.
- **11 languages**, chosen at the first start: English, French, German, Italian, Spanish, Dutch, Danish, Swedish, Norwegian,
  Finnish and Portuguese.
- **Custom content**: objects (`.iff`, `.far`) and skins from the PC game go in a folder on the SD card
  ([how](docs/MODS.md)).
- **Updates itself**: when there is a new version, the game asks at the start whether to download it.
- **Cheats**: the PC cheat console with `rosebud`, `klapaucius`, `move_objects on` and more ([list](docs/CHEATS.md)).
- **Safe saves**: saves use the original file formats, with a progress bar. If the power cuts out mid-save, your game
  is repaired automatically on the next start.
- **A 3D HOME Menu banner**: a swaying 3D "The Sims" logo, visible in stereoscopic 3D.

## Supported consoles

| Console | |
|---|---|
| **New 3DS, New 3DS XL, New 2DS XL** | **Yes** — tested on real hardware |
| Original 3DS, 3DS XL, 2DS | **Trial** — its own file, `sims-old3ds.cia`; slower than on a New 3DS; it starts on a real one, longer play is hardly tested ([more](docs/FEATURES.md#original-3ds--2ds)) |

## Known issues

- **Regular 3DS:** Create-A-Sim froze in a test version. The likely causes are fixed, not confirmed yet.
- The first start takes 1–2 minutes; entering a house takes a few seconds and saving ~5–7 s (SD card speed).
- Some expansion-town features and very long play sessions have so far only been tested on the PC build.
- Small glitches: a Sim saved while sitting stands up after loading; a few icons or texts are simplified.

Full list: [docs/FEATURES.md](docs/FEATURES.md#known-limitations-full-list).

## FAQ / troubleshooting

- **"Could not open file" / "No neighborhood found"** — the game files are in the wrong place. They must be in
  `sdmc:/3ds/sims/` (e.g. `sdmc:/3ds/sims/GameData/`), next to `sims.3dsx`.
- **No sound** — `sdmc:/3ds/dspfirm.cdc` is missing. It is made during the normal custom-firmware setup; otherwise run
  [DSP1](https://github.com/zoogie/DSP1) once.
- **Mac says the extractor "cannot be opened"** — right-click `extract.command` → *Open* → *Open* (first time only).
- **Can I use the .3dsx instead of the CIA?** Yes: start it from the Homebrew Launcher via *title takeover* (hold R
  while starting a game). The CIA is easier.
- **It crashed** — copy `extras/debug` from the download to `sdmc:/3ds/sims/`, play until it happens again, then open
  a [GitHub issue](https://github.com/Ryan3DSMods/Sims3DS/issues) with `sdmc:/3ds/sims/log.txt` and the crash dump
  from `sdmc:/luma/dumps/arm11/`. Please never attach game files.
- **Where are my saves?** `sdmc:/3ds/sims/Saves/` — back it up now and then.

More help: [docs/TROUBLESHOOTING.md](docs/TROUBLESHOOTING.md).

## More documentation

- [Mods and custom content](docs/MODS.md)
- [Features and full list of known limitations](docs/FEATURES.md)
- [Building from source, preparing the SD card by hand, development](docs/BUILDING.md)
- [The 3D HOME Menu banner and banner sound](docs/BANNER.md)
- [Cheats](docs/CHEATS.md)
- [How it is tested](docs/TESTING.md)
- [Making a release](docs/RELEASING.md) (maintainers)
- [Development log](docs/DEVELOPMENT_LOG.md) · [Porting notes](PORTING.md)

## Credits

- 3DS port by Ryan: [Ryan3DSMods on YouTube](https://www.youtube.com/@Ryan3DSMods) and [@ryan3dsmods on TikTok](https://www.tiktok.com/@ryan3dsmods)
- [FreeSims](https://github.com/francot514/FreeSims) (francot514 and contributors) and
  [FreeSO](https://github.com/riperiperi/FreeSO) (riperiperi and the FreeSO contributors), the open-source engines this
  port is translated from
- The Sims by Maxis / Electronic Arts
- 3D logo banner: **"Sims game logo 3D" by [3DTwinkie](https://www.printables.com/@3DTwinkie)** on Printables,
  licensed **CC BY-SA 4.0** ([assets/logo/](assets/logo/ATTRIBUTION.md))
- [devkitPro](https://devkitpro.org/) and libctru, and [pycgfx](https://github.com/skyfloogle/pycgfx) for the 3D banner
- Everything else (fonts, libraries, tools): [CREDITS.md](CREDITS.md)

## How AI was used

The 3DS port code was largely written with Claude, Anthropic's AI assistant. Ryan set the goal, supplied his own copy
of the game, built the versions and tested them on his New 3DS and regular 3DS.

## Licence

Engine code: **MPL-2.0** ([LICENSE](LICENSE)). The 3D logo model and the banner made from it: **CC BY-SA 4.0**.

## Legal

Sims3DS is an unofficial, non-commercial fan project. It is not affiliated with, endorsed, sponsored or approved by
Electronic Arts Inc. or Maxis. "The Sims" and its logo are trademarks of Electronic Arts Inc.; all other trademarks
belong to their owners. This repository and its releases contain **no** game data. To play you must own The Sims
Complete Collection (or the base game and expansions) and use the files from your own copy. Do not ask for, or
share, game files in this repository's issues.
