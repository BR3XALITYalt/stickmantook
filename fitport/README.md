# Fit3 port: Hook Run

A stripped-down native swinging-platformer for the Samsung Galaxy Fit3. This is a separate watch app, not a web page, and it does not modify the browser game.

## Scope

- Six small, hand-authored levels.
- Hold the playfield to attach to the nearest nearby hook.
- Keep holding to swing; release to launch using tangent velocity.
- Gravity, air drag, platform landings, hazards, finish gates, camera follow and restart.
- One geometric stickman. No alternate skins, skin shop, unlock economy, large sprite sheets, music or sound effects.
- Saves only the highest unlocked level. Writes happen on level progression, not every frame.

Game objects are native LVGL boxes. The source includes a compact fixed-point sine table and integer square root, avoiding a dependency on libm or floating-point helper routines.

## Build

The app is built against the Fit3 Toolkit, which remains a separate repository. Clone that toolkit separately and install its documented dependencies, including the ARM embedded compiler.

In Windows CMD, point FIT3_TOOLKIT at the toolkit checkout:

```bat
set FIT3_TOOLKIT=C:\src\fit3-toolkit
fitport\build.bat
```

The script writes fitport\hookrun.f3x and runs the toolkit package validator. The builder requires arm-none-eabi-gcc and the Python dependencies documented by the toolkit.

To install after a successful build:

```bat
set FIT3_TOOLKIT=C:\src\fit3-toolkit
fitport\install.bat
```

Installation uses the toolkit Bluetooth app installer. The watch must already have the Application Hub and required Bluetooth patches. The package targets firmware R390XXU0AZA3; it is not firmware-independent.

## Controls

- Touch and hold in the playfield to catch a nearby hook.
- Release your finger to launch.
- Restart resets the current level.
- Next advances after a level is cleared.
- Tapping the playfield after a miss retries; tapping after a clear advances.

## Layout

All files for this port live in this directory. The website files in the repository root, including index.html, bundle.js, mods.js, poki3.js and images/, are separate and are left unchanged.

## Status

This is the first native gameplay implementation. Source-level physics and level data are present, but an installable package has not yet been built or tested on a physical watch. Build it and validate the F3X package first, then verify touch press/release events, frame rate, collision feel and level layouts on the actual Fit3.
