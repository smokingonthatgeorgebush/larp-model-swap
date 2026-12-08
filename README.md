# larp-model-swap

**Removes the crazy Latina and replaces her with Chad.**

A small `mods\\` add-on for larp that swaps a character model: one main character uses another main character's model.
It changes an entry in memory only. No game files are included or modified.

## Install
1. Back up your saves, or better, use a separate copy of your Larp folder and a separate data folder.
2. Run `./build.sh` (needs the mingw-w64 cross compiler).
3. Copy `swap.dll` into `Larp/mods/`.
4. Start a new game. `swap.log` next to the DLL says what was swapped.

Remove the DLL to undo.

## Limits
- Experimental. Tried on one PC only: Arch Linux, RX 9070 XT, Proton Experimental, larp 1.2.6-linux-rc.1.
- Only title build 1.0.2.1: addresses are fixed.
- Models only, not outfits. Where a scene puts an outfit made for the original model on the new one, it can look broken.
- Missions may misbehave.

## Credits
The idea of redirecting the model entry comes from earlier console patches by ZiZc3 and menxbuka.

Licensed GPL-3.0-or-later.
