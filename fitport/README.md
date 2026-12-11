# Fit3 port: Project Velcro

A stripped-down native swinging-platformer for the Samsung Galaxy Fit3. This is a separate watch app, not a web page, and it does not modify the browser game.

## Scope

- Six small, hand-authored levels.
- Hold the playfield to attach to the nearest nearby hook.
- Keep holding to swing; release to launch using tangent velocity.
- Gravity, air drag, spring-bouncer platforms, hazards, finish gates, camera follow and restart.
- Original-style hook attachment and fixed 1.2x release boost, without compounding.
- Failed attempts automatically restart after a short 850 ms pause.
- The original red Classic character, bumper and finish art, reduced to small 4-bit indexed LVGL bitmaps at watch resolution.
- No alternate skins, cosmetic shop, cosmetic unlocks, music or sound effects.
- Saves only the highest unlocked level. Writes happen on level progression, not every frame.

The scene uses native LVGL objects and `lv_img` descriptors. Six Classic character poses (spawn, three swing poses, ball and victory), the large bumper, and finish artwork are extracted from their original atlases, trimmed, resized to watch-scale canvases and converted to `INDEXED_4BIT` images with an explicit transparent palette entry. The high-resolution atlases and unused skins are not bundled. The fixed-point physics uses a compact sine table and integer square root, avoiding libm and floating-point helper routines. Hook nodes are free-floating anchors; only the active player-to-anchor rope is drawn.

## Build on GitHub, download on Windows

You do **not** need Linux, WSL, Docker, or the ARM compiler installed on your Windows PC to build the app. GitHub Actions builds it on a temporary Ubuntu runner and publishes the resulting `.f3x` as a downloadable artifact.

1. Open the repository's **Actions** tab.
2. Select **Build Fit3 app**.
3. Click **Run workflow** and run it on `main`. Changes under `fitport/` also trigger a build automatically.
4. Open the completed run.
5. Under **Artifacts**, download `project-velcro-f3x`.
6. Extract the ZIP. It contains `project-velcro.f3x`.

The workflow converts the selected original game art into small LVGL bitmaps, runs fixed-point physics smoke checks, compiles with the ARM embedded compiler, and validates the F3X package before uploading it. Failed checks prevent an artifact from being published.

Workflow file: [../.github/workflows/fit3-build.yml](../.github/workflows/fit3-build.yml)

## Install on the watch

The toolkit documents PC Bluetooth installation through Linux only. A GitHub-hosted runner cannot connect to your nearby watch, so it can build the app but cannot install it over Bluetooth.

The toolkit's Android app is the straightforward supported route: open its Apps tab and install the downloaded `.f3x` file. The watch must already have the Application Hub and the required Bluetooth patches. The toolkit has only been tested on firmware R390XXU0AZA3; verify the watch's firmware before attempting installation.

## Controls

- Touch and hold in the playfield to catch a nearby hook.
- Release your finger to launch.
- Restart resets the current level.
- Next advances after a level is cleared.
- A miss automatically restarts after 850 ms. Tapping during the pause retries immediately; tapping after a clear advances.

## Layout

All files for this port live in this directory. The website files in the repository root, including index.html, bundle.js, mods.js, poki3.js and images/, are separate and are left unchanged.

## Status

The cloud build now compiles, generates the three LVGL sprites, validates the F3X package and publishes an artifact. Physical-watch testing is still required for touch event behavior, animation rendering, physics feel, frame rate and stability.
