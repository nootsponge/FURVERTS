# FURVERTS

Created by **ImWeeabooTrash**.

A live fursuit editor for Jason in Grand Theft Auto VI story mode. Put on the Mascot or Chase suit, change it while you play, and watch your back: **the police remember your fursuit, even after you change clothes.**

**[Download FURVERTS.asi](https://github.com/ImWeeabooTrash/FURVERTS/releases/latest)** · [Features](#features) · [Install](#install) · [Guide](#guide) · [Something isn't working](#something-isnt-working) · [FAQ](#faq) · [Ask a question](https://github.com/ImWeeabooTrash/FURVERTS/issues)

## Features

**Police remember your fursuit**
- Commit a crime in the suit, take it off, and get spotted in your street clothes. They now know both, so putting the suit back on won't hide you.
- It works for every outfit they see during a search, not only fursuits. [How it works](#police-remember-your-outfits)

**Build your suit**
- Mascot and Chase, in five parts: head, body, handpaws, footpaws and tail. Mix the two suits as you like
- 256 colours for each colour area: fur, belly, paw pads, fingertips, tail stripe and more
- Face paint in 14 areas, from muzzle and ears to irises and teeth
- Eight expressions, plus a head without ears
- 13 colours for the long loose fur strands
- Four named slots to save whole outfits

**Made to be easy**
- One file to drop in. Nothing to build, set up or restart
- Colours change on Jason live, with a camera that turns to the part you are editing
- Keyboard and controller, with your own key to open it
- Your look saves by itself

**Fits into the game**
- Jason gets his own clothes and hair back when the suit comes off
- His hair doesn't poke through the head
- Ears and tail are hidden in cars and come back when he gets out
- Parts can put themselves back on after a cutscene
- No game files are changed

## What you need

| | |
|---|---|
| Game | Grand Theft Auto VI **1.0.2.1** (build 1794606036). On any other version the mod does nothing |
| [VODKA](https://github.com/skuza-oss/vodka) | made with 0.8.1 |
| [VISE](https://github.com/letilav0/VISE) | made with 1.0.1 |
| [ViceHook](https://github.com/0x000NULL/vicehook) | the script extender Kerosene runs on |
| [Kerosene](https://github.com/ACDevkit/Kerosene) | **0.14.0 or newer** |

Install those first and check that Kerosene's menu opens in the game. FURVERTS is a Kerosene addon and doesn't run without it.

This source also recognizes `vodka-continued.exe` when VODKA Continued uses the same folder layout. Compatibility with VODKA Continued and Proton has not been verified.

On Proton, parent directories outside the VODKA folder may be links or reparse points. FURVERTS still rejects links inside the VODKA folder when writing colour files.

For a build from this repository, open **Actions > Build**, select a successful run, and download the **FURVERTS** artifact. Extract `FURVERTS.asi` from the ZIP before installing it.

## Install

1. Close the game.
2. Download **FURVERTS.asi** from the [latest release](https://github.com/ImWeeabooTrash/FURVERTS/releases/latest).
3. Drop it into `%LOCALAPPDATA%\VODKA\plugins`, next to `Kerosene.asi`. Paste that path into the address bar of a folder window to get there.
4. Start the game through VODKA and load your story save.

That's all. There is nothing to build, run or unpack, and no restart. The first start makes the suit's colour and face files from your own game, which takes about a second.

### Updating

Close the game and replace `FURVERTS.asi`. Your looks and presets stay.

**Coming from 1.0.x?** Delete the old `Furry.asi` from the `plugins` folder first, then drop in `FURVERTS.asi`. Your saved looks, presets and face paint move over by themselves. If you had picked a key for the editor, pick it again (see below). You no longer need Python or `setup.bat`.

### Removing it

1. In the game, choose **Take off suit**, then save and quit.
2. Delete `FURVERTS.asi` from `%LOCALAPPDATA%\VODKA\plugins`.
3. To delete your looks too, remove these two folders:
   - `%LOCALAPPDATA%\VODKA\plugins\Kerosene\addons\furverts`
   - `%LOCALAPPDATA%\VODKA\mods\textures\furverts`

If you coloured the fur strands, look in `%LOCALAPPDATA%\VODKA\mods\platform` as well: the mod keeps `metapeds_*.zmt` files there.

## Guide

### Opening the editor

Open Kerosene's menu, go to **Addons > FURVERTS** and choose **Open FURVERTS**. The editor opens when you close Kerosene's menu.

To open it with one press, set **FURVERTS Key** on that same page. It can be a key, a key combination or two controller buttons. None is set by default, so it never gets in the way of your other mods.

**Automatic recovery** on that page is on by default. If a suit part fails to wear, it restores Jason's previous outfit. Turn it off to inspect a failed wear: the partial appearance stays, and **Take off suit** still restores his outfit. Turning it back on after a failure starts restoration. The setting is remembered between sessions unless saved addon values are disabled in Kerosene.

### Controls

| | Keyboard | Controller (Xbox / PlayStation) |
|---|---|---|
| Move | W S or arrows | D-pad up / down |
| Change a value | A D or arrows | D-pad left / right |
| Open or select | Enter | A / Cross |
| Back or close | Esc | B / Circle |
| Put one colour back to stock | R | X / Square |
| Colour list: next page | Q E | LB RB / L1 R1 |
| Colour list: next colour group | Tab | Y / Triangle |

The bottom of the editor always shows what each button does on the row you are on, and a line that explains the row.

### Your first suit

1. Open the editor and choose **Wear outfit now**. Jason puts on all five parts.
2. Open a part, for example **Body**. The camera turns to it.
3. Set **Base** to Mascot or Chase, then pick colours. They change on Jason as you move through the list.
4. Your look saves by itself. Next time you play, it is still there.

### Home page

| Option | What it does |
|---|---|
| Head, Body, Handpaws, Footpaws, Tail | Opens that part. Mix parts from both suits however you like |
| Wear outfit now | Puts on all five parts with your colours |
| Take off suit | Takes the suit off and gives Jason back the clothes and hair he had before |
| Saved presets | Four slots for whole outfits |

### On every part

| Option | What it does |
|---|---|
| Base | Mascot or Chase. Each one remembers the colours you gave it, so switching back loses nothing |
| Keep on if removed | Puts the part back on if a cutscene or an outfit change removes it |
| Colours | The dyes of that part, 256 to choose from. **Stock** is the original colour, **Off** is no dye |
| Strand colour | The long loose hairs that stick out of the fur, not the fur under them. 13 colours |
| Reset colours to stock | Puts every colour of this part back, fur strands too |

| Part | Colours you can change |
|---|---|
| Body, Mascot | Main fur, arms and legs, belly |
| Body, Chase | Main fur, belly and markings, arms and legs |
| Handpaws | Fur, palm pads, fingertips |
| Footpaws | Fur, toe pads, soles. Jason lies down so you can see the soles |
| Tail | Fur, stripe and tip |
| Head | Whole-head tint, plus face paint below |

### Head: expressions

**Expression** changes brows and eyelids: Neutral, Unimpressed, Surprised, Worried, Angry, Smug, Sleepy, Focused. **No ears** keeps a neutral face and takes the ears off.

### Head: face paint

Fourteen areas, each with its own colour: main coat, cheeks, muzzle, nose, inner ears, outer ears, brows and eye rims, irises, pupils, eye whites, tongue, teeth, muzzle spots and crown.

- **Whole-head tint** goes over the face paint. Leave it on Stock to see your paint.
- Face paint is kept separately for the Mascot head and the Chase head.
- Leave **Texture cache** empty in VODKA's launcher settings. The mod then asks VODKA to read changed faces again, which is what makes face paint live.

### Saved presets

Choose a slot, then **Save and name outfit**. Names can have 20 characters. On a controller: right adds a letter, up and down change it, left erases. **Wear preset** puts an outfit on and replaces what you are editing.

### Things it does by itself

- **Clothes:** what Jason wore comes back when you take the suit off, and the wardrobe keeps his real outfit while the suit is on.
- **Hair:** his hair is hidden under the head so it doesn't poke through, then comes back with the same style and colour.
- **Cars:** ears and tail are hidden while he sits in a car or truck, and come back when he gets out.
- **Hat slot:** if you take only the head off with the game's own menu, the whole suit comes off. Put the head back on that way and the suit comes back too.
- **Saving:** your look saves on its own.

### Police remember your outfits

**In the normal game** the police only remember the last outfit they saw you in. So you could rob a store in the fursuit, change, get seen in street clothes, and put the suit back on. They had forgotten it, and the suit hid you again. That was too easy.

**With FURVERTS** every outfit they see is added to what they know, and it stays there until the search is over:

| What happens | What the police know |
|---|---|
| You commit a crime in the fursuit | The fursuit |
| You get out of sight and change into clothes they haven't seen | Still the fursuit. Your new clothes can hide you |
| They spot you in those clothes | The fursuit **and** the clothes |
| You get out of sight and put the fursuit back on | Both. **They recognise the fursuit** |
| You change into something they never saw | Both, but not this one |
| The search ends, or you are arrested | Nothing. You start clean |

Good to know:

- It counts for every outfit, not only fursuits, and for as many as they see.
- Your bare face counts, as it always did. If they saw your face, new clothes alone won't hide you.
- There is no switch. It's part of the mod.

## Something isn't working

Find your problem here first.

| What you see | What to do |
|---|---|
| FURVERTS isn't in Kerosene's menu | Check that `FURVERTS.asi` is in `%LOCALAPPDATA%\VODKA\plugins`, the same folder as `Kerosene.asi`, and that the name doesn't end in `.asi.txt`. Look at **Settings > Advanced > Addon Settings** in Kerosene: it may be switched off there |
| It says to delete the old Furry.asi | An older version is still in the `plugins` folder. Close the game, delete `Furry.asi`, start again. Your looks are kept |
| "FURVERTS needs Kerosene 0.14" | Update Kerosene |
| It's in the menu, but nothing happens | Your game is probably not 1.0.2.1. The mod switches itself off on every other version |
| "Setup did not finish: the game folder was not found" | Make a text file called `game-folder.txt` in `%LOCALAPPDATA%\VODKA\plugins\Kerosene\addons\furverts`. Put the folder that has `game_scarlett_master.exe` in it on the first line, save, and restart |
| "Setup did not finish: the files are not the expected ones" | Another mod has changed your game's own files, or the game is damaged. Repair or reinstall it, then start again |
| "Colours missing" in the colour list | Setup didn't finish. Start the game again and read the message it shows |
| A suit part fails and the outfit is restored | Reproduce it once, then find the `Wear failed:` warning in `ViceHook.log`. Include that line when asking for help. To inspect the failed appearance, turn off **Automatic recovery** on the FURVERTS addon page; use **Take off suit** afterward |
| Face paint doesn't show | Restart the game once. Set Whole-head tint to Stock. Leave **Texture cache** empty in the launcher. Check that `vise-textures.asi` is in the `plugins` folder |
| The game still shows the old face | Pick the colour again a little away from other people in the same suit |
| "Another mod owns the target" or colours aren't saved | Another mod replaces the same textures. Remove one of the two |
| Fur strands don't change | Take the suit off and wear it again. If that doesn't help, restart |
| Parts disappear after a cutscene | Turn on **Keep on if removed** for those parts, or choose **Wear outfit now** |
| Something of Jason's is missing after Take off suit | Change into any outfit in his wardrobe |
| The key doesn't open it | None is set by default. Set **FURVERTS Key** on its page in Kerosene |
| Antivirus warning | Mod files that load into a game are often flagged by mistake. The source code is here, and you can build the file yourself |

## FAQ

**Can I get banned?** It's for story mode. Don't use mods online.

**Does it work on Lucia?** Not yet.

**Does it work without Kerosene, or with another menu?** No. It is made for Kerosene.

**Does it work on console?** No, it needs VODKA on a PC.

**Will it work after a game update?** Not until the mod is updated. It checks the version and stays off, so it can't harm anything.

**Does it change my game files or my save?** It never changes game files. The suit is something Jason wears, so take it off before you save if you want the save to have his normal clothes.

**Why does it read my game the first time?** The suit colours and face textures belong to the game, so they can't be shared here. The mod makes its own copies from yours, on your PC. Nothing is sent anywhere.

**It asked me to restart once. Why?** Normally it doesn't. If the files couldn't be made before the game loaded, the mod makes them while you play, and face paint works live from the next start.

**Is Apex or the cat suit in it?** No, only Mascot and Chase.

**Do the police forget the fursuit when I change clothes?** No. They remember it, and everything else they saw you in, until the search is over. [How it works](#police-remember-your-outfits)

**Can I turn that off?** No, it's part of the mod.

**Does it write logs?** Suit-part failures are reported through Kerosene to `ViceHook.log`; no separate FURVERTS log is written in normal builds.

**Can I share my look?** Copy a `wardrobe-1.fur` to `wardrobe-4.fur` file from `%LOCALAPPDATA%\VODKA\plugins\Kerosene\addons\furverts` and have the other person put it in the same folder on their PC. The number is the slot.

**Can I use it in videos, or share it?** Yes. A link to this page and a credit are appreciated.

## Still stuck?

[Open an issue](https://github.com/ImWeeabooTrash/FURVERTS/issues). Please ask there and not in private messages, so the answer helps the next person too. Search first, then include:

1. Your FURVERTS, Kerosene, VISE and VODKA versions
2. What you did, step by step
3. What happened, and the exact message if there was one
4. A screenshot if you can

## Build it yourself

You need Visual Studio with **Desktop development with C++**, and [Rust](https://rustup.rs). In `src`, run `build.bat`. It makes `FURVERTS.asi`. `build.bat --test` runs the tests; the ones that need files from the game are skipped if you don't have them.

## Credits

- **ImWeeabooTrash**: creator of FURVERTS
- **Astra (GPT)**: co-developer of the mod
- [Kerosene](https://github.com/ACDevkit/Kerosene) (MIT): the menu, the approach and code for reading and dressing characters, and the heat research behind the police memory
- [ViceHook](https://github.com/0x000NULL/vicehook) (MIT): the script extender
- [VISE](https://github.com/letilav0/VISE) (MIT): the overlay, and the texture layout code
- [vicerpf](https://github.com/0x000NULL/vicerpf) (MIT): reads the game's archives on the first start
- [Soren (@sorenkitsune)](https://x.com/sorenkitsune) on X: fursuit research, including the Chase head styles
- [Foxie117](https://www.youtube.com/@Foxie117) on YouTube: the [GTAFUR mod showcase](https://www.youtube.com/watch?v=XBn0rTyv0sM) that inspired the menu and the camera views

FURVERTS is under the [MIT License](LICENSE). The licences of everything inside it are in [NOTICES.txt](src/NOTICES.txt) and inside the file itself. No game files are included. Not made or endorsed by Rockstar Games or Take-Two.
