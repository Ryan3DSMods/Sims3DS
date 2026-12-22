# Features and known limitations

## Features

- **The full engine**, translated from FreeSims/FreeSO: IFF/FAR file formats, the SimAntics virtual machine with all
  primitives, routing, autonomy, the world renderer (walls, floors, roofs, terrain, water, shadows, three zooms, four
  rotations, floors/walls cut-away), Vitaboy 3D Sims with their animations and outfits.
- **All 7 expansion packs + Deluxe**: Livin' Large, House Party, Hot Date (Downtown), Vacation, Unleashed (pets, Old
  Town), Superstar (Studio Town), Makin' Magic (Magic Town).
- **The original front end**: intro, loading screen, every neighbourhood and town map, family bin, move in / evict,
  options.
- **Create-A-Sim / Create-A-Family** with heads, bodies, personality, bio, children.
- **Live, Buy and Build mode** with the game's own catalogues, pie menus, action queue, motives, jobs, skills,
  relationships (with names and faces), calling neighbours from the phone book, inventory, the clothing dialog, walls/floors/wallpaper/doors/windows/terrain/pools/roofs. A dotted tile grid
  shows on the ground in Buy and Build mode.
- **Audio**: the HIT sound engine (XA/UTK/WAV samples), mode music and radio stations (MP3) — read from your own
  `SoundData/` and `Music/` folders.
- **Travel** by phone/cab to Downtown, Vacation Island, Old Town, Studio Town and Magic Town and back.
- **Saving** in the original file formats (houses, neighbourhoods, families), written so that a power cut or crash
  never leaves you with a broken save (atomic replace + automatic recovery). Houses and characters that are missing from a
  neighbourhood, for example after copying the SD card, are replaced by the game's originals at the next start.
- **Updates**: with Wi-Fi on, the game asks at the start whether to install a new version (Options → Play Options → *Look for
  updates* turns this off; only for the installed `.cia`).
- **Two versions**: one for the New 3DS family and a slower one for the [regular 3DS and 2DS](#original-3ds--2ds).
- **Cheats**: the PC cheat console (`rosebud`, `klapaucius`, `move_objects on`, `set_hour`, ...) — see
  [CHEATS.md](CHEATS.md).
- **Mods**: custom and hacked objects, walls, floors and skins (see [Mods](#mods)).
- **11 languages**: English, French, German, Italian, Spanish, Dutch, Portuguese, Danish, Swedish, Norwegian and Finnish,
  taken from the game's own files (asked once at the first start; later Options → Play Options → Language). The few texts the
  PC game does not have (touch-screen hints) are the port's own translations.
- **Edit empty houses and community lots**: tap an empty house twice and choose *Build*; community lots of every town open
  for building directly. Time stands still and nothing is charged; what you build raises the price of the house.
- **Dual-screen UI**: the lot on the top screen with a pointer (circle pad), a touch view of the lot plus the panels
  (pie menus, motives, queue, catalogue) on the bottom screen.

## Mods

Copy custom content to `sdmc:/3ds/sims/Downloads/` as on the PC, best in a folder of its own (any depth):

- objects as loose `.iff` files or `.far` archives; an object with the same GUID as one of the game's replaces it (hacks);
- wallpapers and floors (`.wll`, `.flr`);
- hacked globals: `GameData/Global/<name>.iff`; hacked objects may also go to `GameData/Objects`, `GameData/UserObjects`,
  `ExpansionShared` or `ExpansionPack*`;
- skins: `GameData/Skins/`.

New, changed and removed files are noticed at the next start. An object whose mod was removed disappears from the houses
the next time they are saved. Objects without catalogue sort data are under "+" (Other). Do not use the name of the
game's own Downloads folders (`Downloads/X/X.far`) for a mod that replaces a game object.

## Original 3DS / 2DS

They have their own file, `sims-old3ds.cia` (`make cia OLD3DS=1`). It is the same game with the same saves; the differences:

- 80 MB memory mode (a loaded house needs ~40 MB of the 72 MB heap, the fullest community lot 43 MB). Not 96 MB: the HOME Menu
  then has too little left and crashes at the start;
- 268 MHz without L2 cache, also on a New 3DS, so it can be tried there;
- names are typed on the game's own keyboard: the system keyboard is a second program that needs system memory;
- the touch screen is redrawn every 4th frame while nothing is pressed, sound is mixed at 16 kHz.

**First tries on a real original 3DS:** it starts and shows the neighbourhoods. Create-A-Sim froze in a test version; the likely
causes (system keyboard, sound thread holding up the game) are fixed, not confirmed yet. Expect fewer frames per second and
stutter at the higher game speeds. The cheat `fps` (L + R + SELECT) shows the frames per second; with the `debug` file,
`log.txt` has a `speed:` line every 5 seconds.
The normal `sims.cia` only shows a message on these consoles.

## Known limitations (full list)

- **Pressing HOME while the game is running** could crash the HOME Menu in 1.0. The game now closes every file and the SD card
  first; returning to the game worked on a New 3DS, the regular 3DS is not tested. **START → Quit** is the safe way.
- **First start takes 1–2 minutes**: the app copies the neighbourhoods into its own save area (~80 MB) and indexes
  every object archive once. Later starts take a few seconds. The caches can be prebuilt on a PC
  ([BUILDING.md](BUILDING.md#faster-first-start-prebuild-the-caches-on-a-pc)).
- **SD card speed** dominates loading: entering a house takes several seconds, a save ~5–7 s (a progress bar is shown).
- **Not yet confirmed on the console** (verified only on the PC build): every expansion town feature in depth (for
  example a full Superstar career or Makin' Magic crafting), very long play sessions on one lot (the heap grows slowly
  as objects pile up — watch `app free` in `log.txt`), and longer play on the original 3DS.
- **The water slide needs a pool ladder** in the same pool, as in the original: without one a Sim walks up, thinks of a ladder
  and gives up. The Water Tool page and a line over the Sim say so.
- **Gameplay is faithful, sometimes harshly so**: kitchen fires at cooking skill 0, unhappy Sims refusing the car pool
  or school bus, the Help System question and the expansion intro letters coming back on each lot load — these
  follow the game's own scripts.
- **Saving while Sims are busy**: a sleeping Sim sleeps on after loading; other actions start again from the beginning
  and the queue is kept. Conversations and other things two Sims were doing on their own are not resumed.
- **Small open issues**: some queue icons fall back to a plain circle; wall sconces can float above the floor with walls
  cut away; text is shortened with "..." in a few tight panels, more often in the longer languages.
- **Polish, Russian and the Asian languages** of the game's files are not offered: the port's fonts are Latin-1.
- **Generated townies** (Downtown, Vacation, Magic Town, Studio Town) are created by the port: their number, names and
  looks are our own choice because the original rules live in the game's executable, which is not used.
- **The intro video** needs a one-time conversion on a PC (the extractor does it when ffmpeg is installed); without it
  the game starts at the loading screen.
- **No online features or multiplayer**; no mouse/keyboard; the Sims Creator tools are not part of the port.
- **3D banner**: the HOME Menu caches banners (reinstall and reboot after changing it).
- Saves are written in the original formats; keep backups of `sdmc:/3ds/sims/Saves/` anyway.

## Screenshots

See the [README](../README.md#screenshots) (pictures in `docs/screenshots/`, taken on a New 3DS). You can make your own
on the console with Luma3DS's screenshot feature: L + Down + SELECT, then *Take screenshot*.
