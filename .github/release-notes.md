**New here? Use the [web builder](https://ryan3dsmods.github.io/Sims3DS/).** It puts the game on your SD card from your own copy, right in your browser. You don't need the files below for that.

Prefer to do it by hand? Download `Sims3DS-<version>.zip` below (under *Assets*) and follow [these steps](https://github.com/Ryan3DSMods/Sims3DS#without-the-web-builder).

## What's new in 1.4.1

- **One damaged wallpaper or floor no longer stops the game.** It ended at the start with "Could not load the game data: Invalid iff file". The game now leaves out the damaged file and starts.
- **The error names the file.** The game can't start without `walls.iff`, `floors.iff` and `Build.iff`. If one of them is damaged, you now see which one, so you know what to copy again.
- Hidden `._` files that a Mac puts on the SD card no longer cause this error.

Still stuck? See [Troubleshooting](https://github.com/Ryan3DSMods/Sims3DS/blob/main/docs/TROUBLESHOOTING.md).

## Also new in 1.4

- **Long visits no longer fill the memory on the regular 3DS.** Things the game makes and removes again, such as snow and plates, are now cleared while you play. After 45 minutes on a busy holiday lot about 10 MB stays free, it was 5 MB.
- **Busy holiday lots run faster on the regular 3DS**: about 30 frames per second at normal speed (was 24), 19 to 26 at speed 2 (was 11 to 14) and about 10 at speed 3 (was 8). At speed 3 about twice as much game time passes.
- **Every action in the queue has a picture.** Some, such as talking to another Sim, showed a plain green circle.

The numbers come from a 3DS emulator; a real console can differ. Heavy moments at top speed are still slow.

## Also new in 1.3

- **Far fewer crashes on the regular 3DS.** On a busy lot the game slowly ran out of memory: first it got slower, then sounds went missing, then it stopped. It now uses much less memory and clears what it no longer needs in time. The New 3DS gains from this too.
- **A warning in time.** Should memory still get low, the game tells you to save and come back to the lot.
- Fixed an error that could occur when closing the game.

## Also new in 1.2

- **Fast forward works on Vacation Island and in the other busy places.** Some lots ran at a few frames per second and stood still for seconds at a time. They are smooth enough to play now, and speeds 2 and 3 really go faster.
- **Trips by car fixed.** Sims who got in for a holiday or another trip could be put back at the mailbox. They now stay in and leave.
- **The whole family arrives in Old Town**, not only the Sim who called.
- **Message windows respond at once.** A quick tap on *OK* could be missed.

Fast forward on a busy lot is still slower than at home, most of all on a regular 3DS.

## Also new in 1.1

- **The game tells you about new versions** when it starts (Wi-Fi) and can install them itself. Coming from 1.0, update by hand once more.
- **11 languages**, chosen at the first start or later in Options.
- **Smoother** scrolling, and much less stutter while placing floors, pools and walls.
- **Tile grid** on the ground in Buy and Build mode.
- **Build on empty houses and community lots**, call neighbours by phone, and see names and faces in the relationship panel.
- **Custom content (mods)**: loose `.iff` files, folders and skins.
- Sims stay asleep and keep their action queue after saving; picking up Sims and light through windows are fixed.
- **Create-A-Sim**: bars, points and buttons stay inside their panels in every language, and browsing many heads and bodies uses far less memory.
- **Missing neighbourhood files are restored**: when houses or characters did not make it to the SD card, the game puts back the originals and says so (before: an empty neighbourhood).
- The game now says that the water slide needs a pool ladder.
- **HOME button fixed**: pressing HOME while playing no longer crashes the HOME Menu.
- On the HOME Menu the game is now called **Sims Complete Collection**.
- **A first version for the regular 3DS, 3DS XL and 2DS.** Pick your console on the website.

## Good to know

- **Already have the game?** Version 1.1 and later offer the update by themselves at the start. From 1.0, use the [updater](https://ryan3dsmods.github.io/Sims3DS/#update): scan a QR code with FBI, or pick your SD card.
- **New 3DS, New 3DS XL, New 2DS XL:** install `sims.cia`. **3DS, 3DS XL, 2DS:** install `sims-old3ds.cia` (slower, still a trial: see below). Custom firmware needed.
- **No game files are included.** The `extractor` in the zip copies them from **your own** The Sims Complete Collection.
- **On a regular 3DS** the game starts and shows the neighbourhoods on a real console; longer play is hardly tested. Create-A-Sim froze there in a test version. The likely causes are fixed, but this is not confirmed yet.
- **1.4.1 has not run on a real 3DS yet.** The fix was tested on a PC with damaged test files.
- **The changes of 1.4 and the memory fixes of 1.3 were not tested on a real console yet**, only in a 3DS emulator and on a PC. The New 3DS version of 1.4 only had a short run in the emulator. If something is off, please open an [issue](https://github.com/Ryan3DSMods/Sims3DS/issues).

The 3D HOME Menu logo is made from "Sims game logo 3D" by [3DTwinkie](https://www.printables.com/@3DTwinkie) (CC BY-SA 4.0).
Unofficial fan project, not affiliated with Electronic Arts or Maxis.
