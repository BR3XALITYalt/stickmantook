# Project Velcro - Agent Instructions

This file is the working guide for contributors and coding agents. Read it before changing the native Fit3 app.

## Project scope

Project Velcro is a native Stickman Hook-style game for the Samsung Galaxy Fit3. The native app lives in `fitport/`; the original browser game and its source data are separate. Keep native changes inside `fitport/` unless the build workflow or documentation genuinely needs changing. Do not replace or casually refactor the browser game.

The app is an F3X application loaded by the Fit3 Toolkit Application Hub. It is not a Tizen app, Wear OS app, APK, or firmware image.

## Important files

| Path | Purpose |
|---|---|
| `fitport/stickman_hook.c` | Native LVGL app, game state, rendering, input, camera, physics, persistence |
| `fitport/prepare_assets.py` | Extracts and converts original artwork into compact indexed-4 LVGL images |
| `fitport/generate_levels.py` | Extracts original START/MIDDLE/FINISH level-part data from `bundle.js` |
| `fitport/physics_smoke.py` | Host-side fixed-point physics and source-structure checks |
| `.github/workflows/fit3-build.yml` | Reproducible build, F3X validation, and artifact upload |
| `fitport/README.md` | User-facing build and installation notes |

The build generates `fitport/generated_assets.h` and `fitport/generated_level_parts.h`. Do not hand-edit generated headers. Change their generators or source inputs instead.

## Current game implementation

- Endless levels are composed from one START, one MIDDLE, and one FINISH part.
- The extracted pools contain 24 compatible START parts, 43 MIDDLE parts, and 31 FINISH parts. Seven START parts requiring custom wall meshes are excluded.
- Selection is independent and with replacement. The original Webpack context order is preserved.
- The original first nine fixed levels and 29 authored recipes are not reproduced. The native app begins in endless generation.
- The app preserves source hook positions, bumper dimensions/rotations/bounce settings, spawn coordinates, finish distances, and the two background choices.
- Hooks use base, near, and active image layers. The rope is rendered as a continuous stretched bitmap.
- The port omits sound, music, alternate skins, the shop, and custom wall-mesh obstacles.

These are implementation facts, not proof that the corresponding behavior is visually correct on the physical watch.

## Open issues - do not mark complete without watch verification

The following defects have been reported during physical testing and remain open until fixed and retested:

1. **Gameplay background is missing.** Trace the full path from source image extraction in `prepare_assets.py`, to the generated image descriptor, to `lv_img_set_src`, object visibility/order, scaling, and camera positioning. Check whether the menu background and gameplay background fail in the same way; that distinguishes an asset/descriptor issue from a gameplay-scene issue.
2. **The lower half of unhooked hooks is missing.** Inspect the original source images and processed output dimensions, transparent padding/cropping, image descriptor dimensions, LVGL clipping, pivots, and the order of the base/near/active layers. Check a hook with overlays hidden as well as the normal layered state.
3. **Spawn positions feel inaccurate.** Compare the original game's spawn coordinate system and player anchor with the native conversion and LVGL sprite anchor. Verify the extracted START spawn coordinates, the 402-unit world scale, camera offset, and player image's visual center. Do not fix this by guessing a constant offset.

Capture a reproducible watch screenshot or short recording for each issue. Record the level/seed and the expected versus observed position. Keep a small debug view or diagnostic logging while investigating, then remove or disable it for release.

## Build and validate

The supported CI build is defined in `.github/workflows/fit3-build.yml`. It runs on Ubuntu 22.04 and uses Python 3.11, `gcc-arm-none-eabi`, NumPy, Pillow, and the Fit3 Toolkit source.

From the repository root, a local build can be reproduced with:

```sh
sudo apt-get update
sudo apt-get install -y gcc-arm-none-eabi python3 python3-pip
python3 -m pip install --upgrade numpy pillow

git clone https://github.com/yksen/fit3-toolkit.git fit3-toolkit

python3 fitport/physics_smoke.py
python3 fitport/prepare_assets.py --output fitport/generated_assets.h
python3 fitport/generate_levels.py --output fitport/generated_level_parts.h

python3 -I fit3-toolkit/src/f3x/build_f3x.py \
  fitport/stickman_hook.c fitport/project-velcro.f3x \
  --name "Project Velcro" \
  --icon fitport/project_velcro_icon.png

python3 -I fit3-toolkit/src/f3x/build_f3x.py \
  --check fitport/project-velcro.f3x
```

A successful `--check` validates the F3X package structure. It does **not** prove that the app launches or renders correctly on a watch.

The GitHub Actions workflow is triggered by pushes affecting `fitport/**` or the workflow file, or manually through **Actions -> Build Fit3 app -> Run workflow**. A documentation-only change to this root file does not trigger a build. The uploaded artifact is named `project-velcro-f3x`; download it from the successful workflow run and extract `project-velcro.f3x`.

## F3X reference and app constraints

Primary references:

- [Fit3 Toolkit repository](https://github.com/yksen/fit3-toolkit)
- [F3X file format and loader reference](https://github.com/yksen/fit3-toolkit/blob/master/docs/f3x.md)
- [F3X builder source](https://github.com/yksen/fit3-toolkit/blob/master/src/f3x/build_f3x.py)
- [Writing native apps](https://github.com/yksen/fit3-toolkit/blob/master/src/watch/apps/README.md)
- [Shared firmware/LVGL declarations](https://github.com/yksen/fit3-toolkit/blob/master/src/watch/ui.h)
- [Toolkit installation and firmware guide](https://github.com/yksen/fit3-toolkit/blob/master/docs/howto.md)

The F3X builder converts the app's freestanding ARM C source into an installable `.f3x` file. It links the app twice to derive relocation entries, packages the app image and icon, and can validate the result with `--check`. The package is transferred to the watch separately; building an F3X file does not install it and does not flash firmware.

Important format/runtime constraints from the toolkit reference:

- The format is toolkit-specific and is unrelated to the older `.f3a` format.
- The documented toolkit build targets firmware **R390XXU0AZA3**. The F3X header carries a firmware identifier, and the Application Hub rejects a package for a different firmware build.
- The app image must be 4-byte aligned and no larger than 32,768 bytes. The full `.f3x` file is larger because it also contains the header, icon, and relocation list.
- The app must not introduce `.data` or `.bss`, or depend on libc/libgcc. Keep mutable state in memory allocated with `app_malloc`; release it with `app_free`.
- Keep app functions and constant data position-independent as required by the builder. Firmware calls must use the declarations in the toolkit's `ui.h` and verified firmware symbols.
- Export the lifecycle with `APP_EXPORT`. The host calls `create`, `back`, and `destroy`; stop timers and release allocated state in `destroy`.
- Do not assume the toolkit's firmware addresses or F3X format are portable to another firmware revision. Recheck the toolkit references before changing them.

For this app, the F3X build command deliberately includes the explicit name and 64x64 PNG icon. Keep the output within the builder's image-size limit. If the builder refuses the image, reduce generated assets or static data without silently dropping game behavior.

## Installing on a watch

Use the Fit3 Toolkit Android app's **Apps** tab to install the extracted `project-velcro.f3x` file. This requires the Application Hub and the toolkit's app-install path to already be set up on the watch.

For the PC installer, follow the toolkit's current device instructions and use its `src/device/f3x_install.py` command. Bluetooth installation requires the relevant Toolkit setup and patches. Do not confuse app installation with the initial firmware/Hub setup. Follow the toolkit's current firmware-specific guide for any first-time setup; do not guess at firmware flashing steps.

## Steps to finish Project Velcro

Work in this order. A build passing on GitHub is necessary, but physical-watch verification is the release gate.

### 1. Fix the reported visual defects

- Reproduce and fix the missing gameplay background.
- Restore the complete visible hook silhouette, including the lower half, in the unhooked state.
- Match original spawn placement and player alignment using measured coordinates.
- Confirm the menu and gameplay scenes both render their intended backgrounds.
- Check image clipping, pivots, zoom, z-order, and the 256x402 display bounds.

### 2. Verify the original-game coordinate mapping

- Trace how source level coordinates are converted to the 402-unit game world.
- Compare a known START part's spawn, first hooks, bumpers, and finish line against the original game.
- Verify player sprite center/feet anchor versus the physics point. Keep physics coordinates separate from artwork offsets.
- Check camera follow/clamping at the beginning, middle, and end of long composed courses.
- Add regression checks for coordinate extraction/composition where possible.

### 3. Complete physical-watch gameplay QA

Test on the supported physical Fit3 firmware, not only in CI:

- Menu launch, touch/hold/release input, restart, next-level progression, and back/close behavior.
- Hook selection, rope attachment and contraction, swing motion, release, and all hook image layers.
- Bumper collision and bounce behavior, including rotated bumpers and explicit bounce-force/angle cases.
- Finish detection, failure/retry, and level transitions.
- Save/restore of level number and seed after closing and reopening the app.
- Long courses, all visible hooks, off-screen hooks, the full bumper list, and sustained frame timing.
- Screen boundaries, clipping, UI overlap, battery/heat behavior, and memory stability.

Record actual watch results separately from host-side test results. `physics_smoke.py` checks equations and source invariants; it cannot validate LVGL rendering, touch behavior, watch performance, or coordinate fidelity.

### 4. Rebuild after every native change

Run the smoke test, regenerate both generated headers, build the F3X package, and run the F3X validator. Confirm the Actions run succeeds and that the artifact is present before calling a build ready.

### 5. Release only after hardware verification

Update `fitport/README.md` with confirmed installation and compatibility details. Keep known limitations visible. Do not describe the app as finished, visually fixed, or watch-tested until the corresponding checks have actually passed.

## Working rules

- Prefer small, testable changes over broad rewrites.
- Preserve original source values unless a measured incompatibility requires a documented conversion.
- Do not hard-code a spawn correction, camera offset, or sprite crop based only on intuition.
- Keep generated assets and level data reproducible from their source scripts.
- Do not edit toolkit internals as a workaround for an app bug. If a toolkit change is truly required, document why and keep it separate.
- After changing physics or level composition, update `physics_smoke.py` with a regression check.
- Report separately what passed in host tests, what passed in F3X validation, and what was tested on the physical watch.
