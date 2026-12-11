# ball-itch

A broomstick-based ball sports game for the Nintendo Gamecube.

## Flight prototype

One rider on a broom over a grey-box pitch, with six goal hoops to fly through. This is milestone 1: the flying has to feel good before anything else is built on it.

## Controls

| Input | Action |
| --- | --- |
| Control stick | Steer. Up is nose down; set `INVERT_PITCH` in `src/main.c` for the opposite. |
| R trigger or A | Boost. Drains a meter, recharges when released. |
| L trigger or B | Brake |
| Start | Reset to the start position |
| Z | Quit |

The HUD has no text: at the bottom left the upper bar is speed and the lower bar is boost, and the row of pips at the top left counts hoops passed. Hoops flash green when you fly through them.

## Build

Needs devkitPPC and libogc (`dkp-pacman -S gamecube-dev` with devkitPro).

```
make                      # produces ball-itch.dol
dolphin-emu -e ball-itch.dol
```

On real hardware, load the `.dol` from SD through Swiss.

## Tests that need no console toolchain

```
make -C test              # simulation tests (31 checks)
make -C test syntax       # compile-check the GameCube sources against stub headers
```

## Layout

```
src/sim/vec.h     vector helpers
src/sim/sim.[ch]  flight model, bounds, hoop passes. Portable C, fixed 60 Hz step,
                  no rendering and no clock, so the dedicated server can run it too.
src/camera.[ch]   chase camera
src/render.[ch]   GX renderer: the only file that touches video hardware
src/main.c        input, fixed-timestep loop
test/             host tests and stub headers
```

## Tuning the feel

Everything is a `#define` at the top of `src/sim/sim.c`:

- `GRIP`: how quickly velocity follows where you face. Lower is drifty, higher is on rails.
- `YAW_RATE_SLOW` / `YAW_RATE_FAST`: turn rate at low and high speed.
- `SLOPE_EFFECT`: how much climbing slows you and diving speeds you up.
- `BOOST_DRAIN` / `BOOST_REGEN`: boost economy.
- Chase camera distance and stiffness are at the top of `src/camera.c`.

## Known limitations

- **Not yet built with devkitPPC.** The simulation is tested, but the renderer, input and Makefile were written without a toolchain available and have only been compile-checked against hand-written stub headers. Expect to fix a few API details on the first real build.
- The simulation runs at a fixed 60 Hz. On PAL (50 Hz display) a step is occasionally doubled, which will show as slight judder. Interpolating the rendered position between steps is the fix.
- Aspect ratio assumes 4:3.
- No collision with the hoop poles or stands; the only boundaries are an oval wall, a floor and a ceiling.
- Arena size, hoop heights and speeds are placeholder guesses to be tuned by playing.
