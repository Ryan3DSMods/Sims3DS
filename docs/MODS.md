# Mods and custom content

Custom content made for the original PC game (The Sims 1) works on the 3DS, from version 1.1 on. You copy it to the SD card;
the game finds it by itself.

## Add a mod

1. **Back up your saves:** copy `3ds/sims/Saves` from the SD card to your computer.
2. **Unpack the mod** if it is a `.zip` or `.rar`.
3. **Copy the files** to the right folder on the SD card:

   | What | File types | Folder on the SD card |
   |---|---|---|
   | Objects, and hacks that replace a game object | `.iff`, `.far` | `3ds/sims/Downloads/` |
   | Wallpapers and floors | `.wll`, `.flr` | `3ds/sims/Downloads/` |
   | Skins, heads and outfits | `.cmx`, `.skn`, `.bmp` (keep them together) | `3ds/sims/GameData/Skins/` |
   | Hacks of the game's global rules | `.iff` | `3ds/sims/GameData/Global/` |

4. **Start the game.** New objects are in Buy mode. Some mods don't say what kind of object they are: look under **+** (Other).

In `Downloads`, give each mod its own folder, for example `3ds/sims/Downloads/MyMod/`. Folders inside folders are fine.

## Remove a mod

Delete its files from the SD card. Its objects disappear from your houses the next time you save them.

## Good to know

- **Programs don't work:** an `.exe`, or a mod that changes the PC game itself. An installer only helps if you can get the
  loose files out of it.
- **Not every mod is tested.** Add a few at a time, so you know which one causes trouble.
- **Large collections** make the start slower and use more memory, most of all on the regular 3DS.
- Hacked objects may also go to `GameData/Objects`, `GameData/UserObjects`, `ExpansionShared` or `ExpansionPack*`.
- An object with the same GUID as one of the game's replaces it. Don't give such a mod the name of one of the game's own
  Downloads folders (`Downloads/X/X.far`).

## It doesn't work

- **The object isn't in the catalogue:** look under **+** (Other), and check that the file is unpacked and in the right folder.
- **"Invalid iff file" at the start:** a wallpaper or floor is damaged, see [Troubleshooting](TROUBLESHOOTING.md).
- **The game crashes or a Sim resets:** take the newest mod out and try again.
- Still stuck? Open an [issue](https://github.com/Ryan3DSMods/Sims3DS/issues) with the name of the mod and where you got it.
  Please never attach files of the game itself.
