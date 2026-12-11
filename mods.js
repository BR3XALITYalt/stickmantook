(() => {
  "use strict";

  // Shared settings are read by the game's physics code.
  const settings = window.__stickmanHookMods = Object.assign({
    removeVelocityCap: true,
    traceHookPath: false
  }, window.__stickmanHookMods || {});

  function createMenu() {
    if (document.getElementById("stickman-mod-toggle")) return;

    const style = document.createElement("style");
    style.textContent = `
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

    document.body.append(toggle, panel);
  }

  if (document.readyState === "loading") {
    document.addEventListener("DOMContentLoaded", createMenu, { once: true });
  } else {
    createMenu();
  }
})();
