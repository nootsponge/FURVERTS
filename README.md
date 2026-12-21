# FURVERTS

Created by **ImWeeabooTrash**.

A live fursuit editor for Jason in Grand Theft Auto VI story mode. Wear the Mascot or Chase suit and change it while you play.

- Mascot and Chase suits, with parts you can mix
- Colours for every part, face paint, fur strand colours and expressions
- Changes show right away, and each suit remembers its own colours
- A camera for each part. Jason lies down so you can see the footpaws
- Take Off brings back his own clothes and hair
- Ears and tail are hidden while he is in a car

## What you need

- Grand Theft Auto VI **1.0.2.1** (build 1794606036). It does nothing on any other version
- [VODKA](https://github.com/skuza-oss/vodka), VISE and Kerosene 0.14 or newer. Made with VODKA 0.8.1, VISE 0.9.1 and Kerosene 0.14.0
- [Python 3](https://www.python.org/downloads/), for setup only

## Install

1. Close the game and back up your saves.
2. Copy `Furry.asi` to `%LOCALAPPDATA%\VODKA\plugins`.
3. Run `setup.bat` and paste your game folder. It makes the colour and face files from your own game, because they can't be shared. It downloads two Python packages (vicerpf and Pillow) and doesn't change any game files.
4. In the VODKA launcher, leave the kept mips setting blank so face paint can update live.
5. Start the game through VODKA. In Kerosene, open **FURVERTS** and choose **Open FURVERTS**. You can set a key or controller combo there. None is set by default.

The first time you use face paint, you may need to restart the game once.

## Good to know

- Story mode and Jason only. It doesn't work on Lucia yet.
- Take the suit off before you save and quit.
- Your looks are saved in `%LOCALAPPDATA%\VODKA\plugins\Kerosene\addons\lee.furry`.
- To remove the mod, take the suit off, close the game, then delete `Furry.asi`, that folder and `%LOCALAPPDATA%\VODKA\mods\textures\lee.furry`.
- It writes no logs.

## Build it yourself

You need Visual Studio with "Desktop development with C++". From `src`, run `build.bat --test`, then `build.bat --ci`.

## Credits

- [Kerosene](https://github.com/ACDevkit/Kerosene) (MIT): the menu, and the approach and code for reading and dressing characters
- [ViceHook](https://github.com/0x000NULL/vicehook) (MIT): the script hook
- [VISE](https://github.com/letilav0/VISE) (MIT): the overlay, and the texture layout code
- [vicerpf](https://github.com/0x000NULL/vicerpf) (MIT): used by setup to read the game's archives
- [Soren (@sorenkitsune)](https://x.com/sorenkitsune) on X: fursuit research, including the Chase head styles
- [Foxie117](https://www.youtube.com/@Foxie117) on YouTube: the [GTAFUR mod showcase](https://www.youtube.com/watch?v=XBn0rTyv0sM) that inspired the menu and the camera views

Licences are in `licenses`. No game files are included. Not made or endorsed by Rockstar Games or Take-Two.
