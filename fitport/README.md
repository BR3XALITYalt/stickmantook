# Fit3 port: Project Velcro

A stripped-down native Stickman Hook port for the Samsung Galaxy Fit3. It is a separate watch app and leaves the browser game untouched.

## Endless course generation

Project Velcro builds indefinite courses from the original game's reusable level-part database:

- 24 compatible original START parts. Seven starts that require custom wall meshes are excluded for now.
- 43 original MIDDLE parts.
- 31 original FINISH parts.

Each generated course selects one part from each pool, preserving the original part coordinates, hook locations, bumper dimensions, rotations, and bounce settings. Middle and finish coordinates are shifted forward by the preceding parts' finish distances, matching the original composer. The background is selected from the two original bitmaps.

Random selection starts immediately, rather than reproducing the first 38 fixed and pre-authored courses. The original Webpack context order is retained. The original endless mode does not shuffle or sort these arrays at runtime: it independently chooses a start, middle, and finish from their ordered pools, with replacement.

The course seed and level number are saved, so reopening the app restores the current generated course. Winning advances to a newly generated course.

## Hook visuals and rope

Each hook is rendered as the original three-layer node: base hook artwork, a pulsing near-hook overlay, and an active-hook overlay. The nearest hook is selected from the full hook list without an artificial range cutoff.

The rope is one continuous white bitmap stretched from the exact hook center to the player. It is hidden when released. This replaces the old row of separated white squares.

## Gameplay and asset budget

The app uses the Classic stickman, original hook artwork, bumper texture, finish artwork, score font, and both original backgrounds, reduced to indexed 4-bit LVGL images. It removes alternate skins, the cosmetic shop, music, and sound effects. Physics uses fixed-point arithmetic and a compact sine table.

Bumpers retain source rotation, dimensions, ordinary bounciness, explicit bounce forces, and bounce angles. The source custom wall-mesh obstacles are not included in these three pools yet.

## Build on GitHub

GitHub Actions builds the installable F3X package on a hosted runner:

1. Open the repository's Actions tab.
2. Select Build Fit3 app and run it on main, or wait for a push to fitport.
3. Open the completed run and download the project-velcro-f3x artifact.
4. Extract the ZIP to obtain project-velcro.f3x.

The build runs fixed-point and pool checks, prepares the original assets and level-part pools, compiles the native app, then validates the F3X package. A failed check prevents artifact publication.

## Install on the watch

Use the Fit3 Toolkit Android app's Apps tab to install the F3X file. The watch must have the Application Hub and required Bluetooth patches. Physical-watch testing remains necessary for touch behavior, performance, and visual alignment.
