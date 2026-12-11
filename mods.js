(() => {
  "use strict";

  // Shared settings are read by the game's physics code.
  // The game uses world units per second. For an MPH display, one world
  // unit is treated as one meter; the reading is therefore physics-derived
  // and uses this explicit scale assumption.
  const GAME_UNITS_PER_METER = 1;
  const METERS_PER_SECOND_TO_MPH = 2.236936292;
  let speedReadout = null;

  const settings = window.__stickmanHookMods = Object.assign({
    removeVelocityCap: true,
    traceHookPath: false,
    currentSpeedMph: 0,
    updateSpeed(gameUnitsPerSecond) {
      const value = Number.isFinite(gameUnitsPerSecond) ? Math.max(0, gameUnitsPerSecond) : 0;
      this.currentSpeedMph = value / GAME_UNITS_PER_METER * METERS_PER_SECOND_TO_MPH;
      if (speedReadout) speedReadout.textContent = this.currentSpeedMph.toFixed(1) + " MPH";
    }
  }, window.__stickmanHookMods || {});

  function createMenu() {
    if (document.getElementById("stickman-mod-toggle")) return;

    const style = document.createElement("style");
    style.textContent = `
      #stickman-speedometer {
        position: fixed;
        z-index: 2147483646;
        left: 14px;
        bottom: 14px;
        box-sizing: border-box;
        min-width: 124px;
        padding: 9px 12px;
        border: 1px solid rgba(255, 255, 255, .3);
        border-radius: 6px;
        background: rgba(18, 18, 18, .88);
        color: #fff;
        font-family: Arial, sans-serif;
        font-size: 17px;
        font-weight: 700;
        font-variant-numeric: tabular-nums;
        text-align: center;
        pointer-events: none;
        text-shadow: 0 1px 2px #000;
      }
      #stickman-mod-toggle,
      #stickman-mod-panel {
        position: fixed;
        z-index: 2147483647;
        box-sizing: border-box;
        font-family: Arial, sans-serif;
        color: #f5f5f5;
      }
      #stickman-mod-toggle {
        top: 12px; right: 12px; padding: 9px 13px;
        border: 1px solid #555; border-radius: 5px;
        background: #171717; color: #fff;
        font-size: 12px; font-weight: 700; letter-spacing: .08em;
        cursor: pointer;
      }
      #stickman-mod-panel {
        top: 50px; right: 12px; width: 270px; padding: 14px;
        border: 1px solid #555; border-radius: 6px;
        background: rgba(20, 20, 20, .97);
        box-shadow: 0 5px 24px rgba(0, 0, 0, .45);
        font-size: 13px;
      }
      #stickman-mod-panel[hidden] { display: none; }
      #stickman-mod-panel h2 {
        margin: 0 0 12px; font-size: 15px; font-weight: 700;
      }
      #stickman-mod-panel label {
        display: flex; align-items: flex-start; gap: 9px;
        margin: 11px 0; line-height: 1.35; cursor: pointer;
      }
      #stickman-mod-panel input {
        flex: 0 0 auto; width: 15px; height: 15px;
        margin: 1px 0 0; accent-color: #55d6ff;
      }
      #stickman-mod-panel .hint {
        margin: 12px 0 0; color: #aaa;
        font-size: 11px; line-height: 1.4;
      }
    `;
    document.head.appendChild(style);

    const toggle = document.createElement("button");
    toggle.id = "stickman-mod-toggle";
    toggle.type = "button";
    toggle.textContent = "MODS";
    toggle.setAttribute("aria-controls", "stickman-mod-panel");
    toggle.setAttribute("aria-expanded", "false");

    const panel = document.createElement("section");
    panel.id = "stickman-mod-panel";
    panel.hidden = true;
    panel.setAttribute("aria-label", "Stickman Hook mod menu");

    const heading = document.createElement("h2");
    heading.textContent = "Stickman Hook Mods";
    panel.appendChild(heading);

    function addOption(labelText, settingName) {
      const label = document.createElement("label");
      const input = document.createElement("input");
      const text = document.createElement("span");

      input.type = "checkbox";
      input.checked = Boolean(settings[settingName]);
      text.textContent = labelText;

      input.addEventListener("change", () => {
        settings[settingName] = input.checked;
      });

      label.append(input, text);
      panel.appendChild(label);
    }

    addOption("Remove velocity caps (hooks + bouncers)", "removeVelocityCap");
    addOption("Trace hooked circle path", "traceHookPath");

    const hint = document.createElement("p");
    hint.className = "hint";
    hint.textContent = "The path trace follows the player while hooked. Press F2 to toggle this menu.";
    panel.appendChild(hint);

    function setOpen(open) {
      panel.hidden = !open;
      toggle.setAttribute("aria-expanded", String(open));
    }

    toggle.addEventListener("click", () => setOpen(panel.hidden));
    document.addEventListener("keydown", (event) => {
      if (event.code === "F2") {
        event.preventDefault();
        setOpen(panel.hidden);
      }
    });

    const speedometer = document.createElement("output");
    speedometer.id = "stickman-speedometer";
    speedometer.setAttribute("aria-label", "Current physics speed");
    speedometer.textContent = settings.currentSpeedMph.toFixed(1) + " MPH";
    speedReadout = speedometer;

    document.body.append(speedometer, toggle, panel);
  }

  if (document.readyState === "loading") {
    document.addEventListener("DOMContentLoaded", createMenu, { once: true });
  } else {
    createMenu();
  }
})();
