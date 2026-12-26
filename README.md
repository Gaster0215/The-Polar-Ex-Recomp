# The-Polar-Ex-Recomp

A static recompilation of *The Polar Express* (Game Boy Advance) into a native
64-bit Windows program, with a true 16:9 view and joystick support. Built on
[gbarecomp](https://github.com/mstan/gbarecomp).

**No game is included.** There is no ROM, game code, artwork or prebuilt
program here. You need your own copy of the USA/Europe ROM
(SHA-1 `a2f940ae658d2527f78a901a2ef5a66929397579`).

## Features

- 284x160 view during gameplay, using real level data and sprites (no stretching)
- Gamepads, including the analog stick, plus generic joysticks and arcade sticks
- No Nintendo BIOS needed: uses the free
  [Cult-of-GBA BIOS](https://github.com/Cult-of-GBA/BIOS)

## Build

On Ubuntu 24.04 or WSL:

```sh
sudo apt install git cmake ninja-build g++ python3 curl zip mingw-w64 libz-mingw-w64-dev
./build.sh /path/to/your-rom.gba
```

The playable folder appears in `dist/PolarExpressWide`. Keep it to yourself: it
contains your ROM and code translated from it.

## Controls

| Game | Keyboard | Gamepad |
|---|---|---|
| Move | Arrows | D-pad or left stick |
| A / B | X / Z | Bottom / right face button |
| L / R | C / V | Shoulders |
| Start / Select | Enter / Right Shift | Start / Back |

`Alt+Enter` fullscreen, `Tab` fast forward, `Shift+P` pause, `Shift+F1`-`F9`
save state, `F1`-`F9` load state. Generic joystick buttons are set in
`joystick.ini`. Use `--view-width 240` for the original shape.

## Status

Early. Tested on the opening menus, the intro and part of the first level.

- Later levels and minigames are untested.
- Tested under Wine, not on real Windows. Sound has not been checked.
- Controllers were tested with simulated devices only.
- The HUD stays where it was on the original screen.
- Enemy activation still uses the original screen width.
- Some code still runs through the interpreter.

## Layout

| Path | Contents |
|---|---|
| `src/widescreen.cpp` | Level map decoder for the side margins, sprite clip widening |
| `src/joystick.cpp` | Analog stick and generic joystick input |
| `config/` | Function addresses that guide the recompiler |
| `patches/` | Small change to gbarecomp that gives the port access to game memory |
| `tests/joystick_test.cpp` | Input tests using SDL virtual devices |

## License and credits

PolyForm Noncommercial 1.0.0 (see `LICENSE.md`), matching gbarecomp by Matthew
Stanley. The patch in `patches/` modifies gbarecomp. SDL2 is under the zlib
license; the replacement BIOS is under MIT.

This is an unofficial fan project, not affiliated with or endorsed by the game's
publisher, developer or rights holders.
