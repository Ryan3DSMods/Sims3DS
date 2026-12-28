# Troubleshooting

- **Log file:** copy the empty file `extras/debug` from the release zip to `sdmc:/3ds/sims/debug` (or create an empty
  file with that name). The app then writes `sdmc:/3ds/sims/log.txt`: one line per loading step with the time and
  free memory. The last `step` line shows where a hang or crash happened; `FATAL:` lines carry the error shown on
  screen; `app free` below ~10 MB means memory trouble; `WARNING: could not write` means the SD card is full. Delete
  `debug` again for normal play (logging costs a little SD time).
- **"Could not open file …" / "No objects found" / "No neighborhood found":** the data is not where the app looks.
  Check that `sdmc:/3ds/sims/GameData/Objects/Objects.far` and `sdmc:/3ds/sims/UserData/Neighborhood.iff` exist (not
  `sdmc:/3ds/sims/sims/...` or `sdmc:/3ds/sims/3ds/...`).
- **"Could not load the game data: Invalid iff file":** a wall or floor file on the SD card is damaged or empty.
  - **1.4 and older** don't say which file. Move your mods out of `sdmc:/3ds/sims/Downloads/` and try again: one bad `.wll` or `.flr`
    is enough. On a Mac, also delete the hidden files that start with `._` (Cmd+Shift+. shows them) in `Downloads`,
    `GameData/Walls` and `GameData/Floors`.
  - **Newer versions** leave out a bad `.wll` or `.flr` (`log.txt` has a `WARNING: ... skipped` line) and name the file if the game
    needs it (`walls.iff`, `floors.iff` or `Build.iff` in `GameData`).
  - Still there: copy the named file again from your own game, or back up `Saves` and run the web builder again.
- **HOME Menu crashes after pressing HOME in-game:** fixed in 1.1; update the game.
- **Fast forward does nothing on holiday, or a Sim does not leave with the car:** fixed in 1.2; update the game.
- **Slower and slower, sounds missing or looping, then a crash (mostly on a regular 3DS):** the game ran out of memory;
  much improved in 1.3 and 1.4, update the game. If it says that memory is almost full: save, go to the neighborhood and come back.
- **Crashes:** Luma3DS writes crash dumps to `sdmc:/luma/dumps/arm11/` (`crash_dump_*.dmp`). Please attach the dump
  and `log.txt` to a [GitHub issue](https://github.com/Ryan3DSMods/Sims3DS/issues).
- **No sound:** `sdmc:/3ds/dspfirm.cdc` is missing (made by the standard custom-firmware setup; otherwise run
  [DSP1](https://github.com/zoogie/DSP1) once), or `SoundData/` / `Music/` were not copied.
- **An empty neighbourhood** (map without houses): the house files in `sdmc:/3ds/sims/Saves/UserData…/Houses` are missing, for
  example after an SD card copy that was cut short. From 1.1 on the next start puts the original houses back and says so. For
  your own houses, copy the `Saves` folder again.
- **The game is in the wrong language:** in a house, Options → Play Options → *Language*, then start the game again. Or delete
  `sdmc:/3ds/sims/Saves/sims_options.txt`: the game asks again (your other options go back to normal too).
- **Save recovery:** saves are written as `<file>.new`, then the old file is renamed to `.bak`, then `.new` replaces it.
  If a crash or power cut interrupts this, the next start repairs it automatically (log line `[save] RECOVERED`). If a
  neighbourhood cannot be loaded at all, the app offers to restore that neighbourhood from your original game data
  (the damaged folder is kept as `UserDataN.damaged`).
- **Start over:** delete `sdmc:/3ds/sims/Saves/` (your game!) and `sdmc:/3ds/sims/cache/` (then run the extractor
  again if you want the intro back, or copy `cache/intro.*` aside first).
- **Slow first start:** prebuild the caches on a PC ([BUILDING.md](BUILDING.md#faster-first-start-prebuild-the-caches-on-a-pc)).
- **No intro:** install ffmpeg and run the extractor again, or convert it by hand
  ([BUILDING.md](BUILDING.md#the-intro-video)).
- **The game never says there is a new version:** Wi-Fi must be on, *Look for updates* ticked in Play Options, the date of
  the console right (secure websites need it) and the game installed as `.cia`. `log.txt` has an `update:` line with the reason.
- **The old name still shows on the HOME Menu:** the HOME Menu remembers names and icons. Delete the app in FBI (your game
  files and saves in `3ds/sims` are not touched), restart the console, install `sims.cia` again.
- **HOME Menu banner did not change** after reinstalling: the HOME Menu caches banners — uninstall the CIA, reboot,
  install again.
- **"Out of memory" or a crash right after starting the .3dsx:** use the CIA, or title takeover (hold R while starting
  a game) for the .3dsx.

## The extractor

- **macOS: "cannot be opened because it is from an unidentified developer":** right-click `extract.command` → *Open* →
  *Open*. Only needed the first time.
- **"Python 3.8 or newer is needed":** install Python from <https://www.python.org/downloads/> (Windows: tick *Add
  python.exe to PATH*), then run the extractor again.
- **"unshield … was not found"** (disc images only): macOS `brew install unshield` (the extractor offers it when
  Homebrew is installed); Linux `sudo apt install unshield` / `sudo dnf install unshield` / `sudo pacman -S unshield`.
  On Windows the easiest way is to install the game from your discs and pick the installed folder instead.
- **"MISSING: …" at the end:** not all discs were in the folder, or the installed game is incomplete.
- Run `python3 extract_complete_collection.py <folder> --dry-run` to see what it would do without copying anything.
