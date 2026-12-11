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
    unlockAllSkins: false,
    gravityMultiplier: 1,
    bounceMultiplier: 1,
    releaseBoost: 1,
    noFail: false,
    freecamEnabled: false,
    trackStickmanCamera: false,
    cameraSmoothing: 0,
    hitboxDebug: false,
    flyCameraEnabled: false,
    flyCameraMoveX: 0,
    flyCameraMoveY: 0,
    flyCameraZoom: 1,
    showWholeMap: false,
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
        top: calc(env(safe-area-inset-top, 0px) + 10px);
        right: calc(env(safe-area-inset-right, 0px) + 10px);
        min-height: 42px;
        padding: 10px 14px;
        border: 1px solid #555; border-radius: 5px;
        background: #171717; color: #fff;
        font-size: 12px; font-weight: 700; letter-spacing: .08em;
        cursor: pointer;
        touch-action: manipulation;
      }
      #stickman-mod-panel {
        top: calc(env(safe-area-inset-top, 0px) + 60px);
        right: calc(env(safe-area-inset-right, 0px) + 10px);
        width: min(300px, calc(100vw - 20px));
        max-height: calc(100vh - 76px);
        max-height: calc(100dvh - 76px - env(safe-area-inset-top, 0px) - env(safe-area-inset-bottom, 0px));
        padding: 12px;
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
      #stickman-mod-panel {
        max-height: 78vh;
        overflow-y: auto;
      }
      #stickman-mod-panel .mod-range {
        margin: 13px 0;
      }
      #stickman-mod-panel .mod-range label {
        display: flex;
        align-items: center;
        justify-content: space-between;
        gap: 8px;
        margin: 0;
        cursor: default;
      }
      #stickman-mod-panel .mod-range output {
        color: #9deaff;
        font-variant-numeric: tabular-nums;
      }
      #stickman-mod-panel input[type="range"] {
        display: block;
        width: 100%;
        height: auto;
        margin: 8px 0 0;
        accent-color: #55d6ff;
      }
      #stickman-mod-panel .hint {
        margin: 12px 0 0; color: #aaa;
        font-size: 11px; line-height: 1.4;
      }
      #stickman-freecam-help {
        position: fixed;
        z-index: 2147483646;
        left: max(10px, env(safe-area-inset-left, 0px));
        right: max(10px, env(safe-area-inset-right, 0px));
        bottom: calc(env(safe-area-inset-bottom, 0px) + 10px);
        max-width: 430px;
        margin: 0 auto;
        box-sizing: border-box;
        padding: 9px 12px;
        border: 1px solid rgba(255,255,255,.3);
        border-radius: 6px;
        background: rgba(18,18,18,.9);
        color: #fff;
        font: 12px/1.5 Arial, sans-serif;
        text-align: center;
        pointer-events: none;
      }
      #stickman-freecam-reset {
        display: block;
        width: 100%;
        margin-top: 10px;
        padding: 8px;
        border: 1px solid #666;
        border-radius: 4px;
        background: #292929;
        color: #fff;
        font: inherit;
        cursor: pointer;
      }
      body.stickman-freecam canvas {
        position: fixed !important;
        top: 0 !important;
        left: 0 !important;
        width: 100vw !important;
        height: 100vh !important;
        height: 100dvh !important;
        touch-action: none;
        transform-origin: 50% 50%;
        transform-style: preserve-3d;
        backface-visibility: hidden;
        will-change: transform;
      }
      @media (max-width: 600px) {
        #stickman-mod-panel label { min-height: 30px; }
        #stickman-mod-panel input:not([type="range"]) {
          width: 20px; height: 20px; margin-top: 0;
        }
        #stickman-mod-panel input[type="range"] {
          min-height: 34px;
        }
        #stickman-speedometer {
          left: calc(env(safe-area-inset-left, 0px) + 10px);
          bottom: calc(env(safe-area-inset-bottom, 0px) + 10px);
          min-width: 108px;
          padding: 8px 10px;
          font-size: 15px;
        }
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

    const freecam = {
      enabled: false,
      yaw: -16,
      pitch: 12,
      roll: 0,
      zoom: 1.06,
      x: 0,
      y: 0,
      dragging: false,
      lastTime: 0,
      keys: new Set(),
      frame: 0
    };
    let freecamHelp = null;

    function getGameCanvas() {
      return document.querySelector("canvas");
    }

    function applyFreecamTransform() {
      const canvas = getGameCanvas();
      if (!canvas || !freecam.enabled) return;
      canvas.style.transform =
        "perspective(1100px) translate3d(" + freecam.x.toFixed(1) + "px," +
        freecam.y.toFixed(1) + "px,0) rotateX(" + freecam.pitch.toFixed(2) +
        "deg) rotateY(" + freecam.yaw.toFixed(2) + "deg) rotateZ(" +
        freecam.roll.toFixed(2) + "deg) scale(" + freecam.zoom.toFixed(3) + ")";
    }

    function resetFreecam() {
      freecam.yaw = -16;
      freecam.pitch = 12;
      freecam.roll = 0;
      freecam.zoom = 1.06;
      freecam.x = 0;
      freecam.y = 0;
      applyFreecamTransform();
    }

    let previousWholeMapSetting = false;

    function setFreecamEnabled(enabled) {
      freecam.enabled = Boolean(enabled);
      settings.freecamEnabled = freecam.enabled;
      document.body.classList.toggle("stickman-freecam", freecam.enabled);

      const wholeMapCheckbox = document.getElementById("stickman-show-whole-map-checkbox");
      if (freecam.enabled) {
        previousWholeMapSetting = Boolean(settings.showWholeMap);
        settings.showWholeMap = true;
        if (wholeMapCheckbox) wholeMapCheckbox.checked = true;
        // Fit every rendered level object into the game camera before applying the 3D orbit.
        freecam.zoom = 0.92;
        if (freecamHelp) freecamHelp.hidden = false;
        applyFreecamTransform();
        if (!freecam.frame) freecam.frame = requestAnimationFrame(freecamLoop);
      } else {
        settings.showWholeMap = previousWholeMapSetting;
        if (wholeMapCheckbox) wholeMapCheckbox.checked = settings.showWholeMap;
        freecam.dragging = false;
        freecam.keys.clear();
        const canvas = getGameCanvas();
        if (canvas) canvas.style.removeProperty("transform");
        if (freecamHelp) freecamHelp.hidden = true;
        if (freecam.frame) cancelAnimationFrame(freecam.frame);
        freecam.frame = 0;
        freecam.lastTime = 0;
      }
    }

    function freecamLoop(timestamp) {
      if (!freecam.enabled) {
        freecam.frame = 0;
        return;
      }
      const dt = freecam.lastTime ? Math.min((timestamp - freecam.lastTime) / 1000, 0.05) : 0;
      freecam.lastTime = timestamp;
      const speed = freecam.keys.has("shift") ? 900 : 420;
      const distance = speed * dt;
      let changed = false;

      if (freecam.keys.has("w")) { freecam.y += distance; changed = true; }
      if (freecam.keys.has("s")) { freecam.y -= distance; changed = true; }
      if (freecam.keys.has("a")) { freecam.x += distance; changed = true; }
      if (freecam.keys.has("d")) { freecam.x -= distance; changed = true; }
      if (freecam.keys.has("q")) { freecam.roll -= 55 * dt; changed = true; }
      if (freecam.keys.has("e")) { freecam.roll += 55 * dt; changed = true; }

      if (changed) applyFreecamTransform();
      freecam.frame = requestAnimationFrame(freecamLoop);
    }

    const canvasWatcher = new MutationObserver(() => {
      if (freecam.enabled && getGameCanvas()) applyFreecamTransform();
    });
    canvasWatcher.observe(document.documentElement, { childList: true, subtree: true });

    // Touch freecam: one finger orbits; two fingers pan and pinch to zoom.
    const touchPointers = new Map();
    let lastTouchCenter = null;
    let lastTouchDistance = 0;

    function isGameCanvasTarget(target) {
      const canvas = getGameCanvas();
      return Boolean(canvas && (target === canvas || canvas.contains(target)));
    }

    function updateTouchBaseline() {
      const points = Array.from(touchPointers.values());
      if (points.length >= 2) {
        const a = points[0];
        const b = points[1];
        lastTouchCenter = { x: (a.x + b.x) / 2, y: (a.y + b.y) / 2 };
        lastTouchDistance = Math.hypot(a.x - b.x, a.y - b.y);
      } else {
        lastTouchCenter = null;
        lastTouchDistance = 0;
      }
    }

    function endTouchPointer(event) {
      if (!touchPointers.has(event.pointerId)) return false;
      touchPointers.delete(event.pointerId);
      updateTouchBaseline();
      event.preventDefault();
      event.stopImmediatePropagation();
      return true;
    }

    document.addEventListener("pointerdown", event => {
      if (!freecam.enabled) return;
      if (event.pointerType === "touch") {
        if (!isGameCanvasTarget(event.target)) return;
        touchPointers.set(event.pointerId, { x: event.clientX, y: event.clientY });
        updateTouchBaseline();
        event.preventDefault();
        event.stopImmediatePropagation();
        return;
      }
      if (event.button !== 2) return;
      freecam.dragging = true;
      event.preventDefault();
      event.stopImmediatePropagation();
    }, true);

    document.addEventListener("pointermove", event => {
      if (!freecam.enabled) return;

      if (touchPointers.has(event.pointerId)) {
        const previous = touchPointers.get(event.pointerId);
        const current = { x: event.clientX, y: event.clientY };
        const dx = current.x - previous.x;
        const dy = current.y - previous.y;
        touchPointers.set(event.pointerId, current);

        if (touchPointers.size === 1) {
          freecam.yaw += dx * 0.32;
          freecam.pitch = Math.max(-65, Math.min(65, freecam.pitch - dy * 0.32));
        } else {
          const points = Array.from(touchPointers.values()).slice(0, 2);
          const center = {
            x: (points[0].x + points[1].x) / 2,
            y: (points[0].y + points[1].y) / 2
          };
          const distance = Math.hypot(points[0].x - points[1].x, points[0].y - points[1].y);

          if (lastTouchCenter) {
            freecam.x += center.x - lastTouchCenter.x;
            freecam.y += center.y - lastTouchCenter.y;
          }
          if (lastTouchDistance > 0 && distance > 0) {
            freecam.zoom = Math.max(0.5, Math.min(2.1, freecam.zoom * distance / lastTouchDistance));
          }
          lastTouchCenter = center;
          lastTouchDistance = distance;
        }

        applyFreecamTransform();
        event.preventDefault();
        event.stopImmediatePropagation();
        return;
      }

      if (!freecam.dragging) return;
      freecam.yaw += event.movementX * 0.24;
      freecam.pitch = Math.max(-65, Math.min(65, freecam.pitch - event.movementY * 0.24));
      applyFreecamTransform();
      event.preventDefault();
      event.stopImmediatePropagation();
    }, true);

    document.addEventListener("pointerup", event => {
      if (endTouchPointer(event)) return;
      if (event.button === 2) freecam.dragging = false;
    }, true);

    document.addEventListener("pointercancel", endTouchPointer, true);

    document.addEventListener("contextmenu", event => {
      if (freecam.enabled) event.preventDefault();
    }, true);

    document.addEventListener("wheel", event => {
      if (settings.flyCameraEnabled) {
        settings.flyCameraZoom = Math.max(0.2, Math.min(4,
          (Number(settings.flyCameraZoom) || 1) * Math.exp(-event.deltaY * 0.001)));
        event.preventDefault();
        event.stopImmediatePropagation();
        return;
      }
      if (!freecam.enabled) return;
      freecam.zoom = Math.max(0.5, Math.min(2.1, freecam.zoom * Math.exp(-event.deltaY * 0.001)));
      applyFreecamTransform();
      event.preventDefault();
    }, { capture: true, passive: false });

    // Draw collision/debug bounds in a transparent layer above the game canvas.
    const hitboxCanvas = document.createElement("canvas");
    hitboxCanvas.id = "stickman-hitbox-debug";
    hitboxCanvas.style.cssText = "position:fixed;z-index:2147483645;pointer-events:none;display:none;";
    document.body.appendChild(hitboxCanvas);
    const hitboxContext = hitboxCanvas.getContext("2d");
    settings.drawHitboxes = function(scene) {
      const gameCanvas = getGameCanvas();
      if (!settings.hitboxDebug || !gameCanvas || !scene || !scene.container) {
        hitboxCanvas.style.display = "none";
        return;
      }
      const rect = gameCanvas.getBoundingClientRect();
      const dpr = window.devicePixelRatio || 1;
      hitboxCanvas.style.display = "block";
      hitboxCanvas.style.left = rect.left + "px";
      hitboxCanvas.style.top = rect.top + "px";
      hitboxCanvas.style.width = rect.width + "px";
      hitboxCanvas.style.height = rect.height + "px";
      const width = Math.max(1, Math.round(rect.width * dpr));
      const height = Math.max(1, Math.round(rect.height * dpr));
      if (hitboxCanvas.width !== width || hitboxCanvas.height !== height) {
        hitboxCanvas.width = width;
        hitboxCanvas.height = height;
      }
      const ctx = hitboxContext;
      ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
      ctx.clearRect(0, 0, rect.width, rect.height);
      ctx.lineWidth = 1.5;
      ctx.strokeStyle = "rgba(255,70,70,.95)";
      ctx.fillStyle = "rgba(255,70,70,.9)";

      function drawTree(object) {
        if (!object || object.visible === false) return;
        if (object !== scene.container && typeof object.getBounds === "function") {
          try {
            const bounds = object.getBounds();
            if (bounds && Number.isFinite(bounds.x) && Number.isFinite(bounds.y) &&
                Number.isFinite(bounds.width) && Number.isFinite(bounds.height)) {
              ctx.strokeRect(bounds.x - rect.left, bounds.y - rect.top,
                bounds.width, bounds.height);
            }
          } catch (_) {}
        }
        if (object.children) object.children.forEach(drawTree);
      }
      if (scene.container.children) scene.container.children.forEach(drawTree);

      // The game fails the run beyond x < 0 and y > 1.15 world units.
      const bounds = scene.container.getLocalBounds();
      const matrix = scene.container.worldTransform;
      const toScreen = (x, y) => ({
        x: matrix.a * x + matrix.c * y + matrix.tx - rect.left,
        y: matrix.b * x + matrix.d * y + matrix.ty - rect.top
      });
      const left = bounds.x - 0.5;
      const right = bounds.x + bounds.width + 0.5;
      const top = bounds.y - 0.5;
      const bottom = bounds.y + bounds.height + 0.5;
      const xTop = toScreen(0, top), xBottom = toScreen(0, bottom);
      const yLeft = toScreen(left, 1.15), yRight = toScreen(right, 1.15);
      const xOutsideA = toScreen(left, top), xOutsideB = toScreen(0, bottom);
      const yOutsideA = toScreen(left, 1.15), yOutsideB = toScreen(right, bottom);
      ctx.save();

      // Shade and outline the actual fail regions, not just their threshold lines.
      // The regions deliberately extend beyond the visible level bounds.
      ctx.fillStyle = "rgba(255,70,70,.10)";
      ctx.strokeStyle = "rgba(255,90,90,.95)";
      ctx.setLineDash([5, 4]);
      ctx.beginPath();
      ctx.rect(xOutsideA.x, xOutsideA.y,
        xOutsideB.x - xOutsideA.x, xOutsideB.y - xOutsideA.y);
      ctx.rect(yOutsideA.x, yOutsideA.y,
        yOutsideB.x - yOutsideA.x, yOutsideB.y - yOutsideA.y);
      ctx.fill();
      ctx.stroke();

      ctx.strokeStyle = "rgba(70,220,255,.95)";
      ctx.fillStyle = "rgba(70,220,255,.95)";
      ctx.beginPath();
      ctx.moveTo(xTop.x, xTop.y); ctx.lineTo(xBottom.x, xBottom.y);
      ctx.moveTo(yLeft.x, yLeft.y); ctx.lineTo(yRight.x, yRight.y);
      ctx.stroke();
      ctx.setLineDash([]);
      ctx.font = "11px Arial";
      ctx.fillText("OUT OF BOUNDS: X < 0", xTop.x + 4, xTop.y + 12);
      ctx.fillText("OUT OF BOUNDS: Y > 1.15", yLeft.x + 4, yLeft.y - 4);
      ctx.restore();
    };
    settings.clearHitboxes = function() {
      hitboxCanvas.style.display = "none";
      hitboxContext.clearRect(0, 0, hitboxCanvas.width, hitboxCanvas.height);
    };

    function isTypingTarget(target) {
      return target && (target.isContentEditable ||
        /^(INPUT|TEXTAREA|SELECT|BUTTON)$/.test(target.tagName));
    }

    const flyCameraKeys = new Set();
    let flyCameraFrame = 0;
    let flyCameraLastTime = 0;

    function setFlyCameraEnabled(enabled) {
      settings.flyCameraEnabled = Boolean(enabled);
      const checkbox = document.getElementById("stickman-fly-camera-checkbox");
      if (checkbox) checkbox.checked = settings.flyCameraEnabled;
      if (settings.flyCameraEnabled) {
        settings.flyCameraMoveX = 0;
        settings.flyCameraMoveY = 0;
        if (!flyCameraFrame) flyCameraFrame = requestAnimationFrame(flyCameraLoop);
      } else {
        flyCameraKeys.clear();
        settings.flyCameraMoveX = 0;
        settings.flyCameraMoveY = 0;
        flyCameraLastTime = 0;
        if (flyCameraFrame) cancelAnimationFrame(flyCameraFrame);
        flyCameraFrame = 0;
      }
    }

    function flyCameraLoop(timestamp) {
      if (!settings.flyCameraEnabled) {
        flyCameraFrame = 0;
        return;
      }
      const dt = flyCameraLastTime ? Math.min((timestamp - flyCameraLastTime) / 1000, 0.05) : 0;
      flyCameraLastTime = timestamp;
      const speed = flyCameraKeys.has("shift") ? 3.5 : 1.25;
      settings.flyCameraMoveX = ((flyCameraKeys.has("a") ? 1 : 0) -
        (flyCameraKeys.has("d") ? 1 : 0)) * speed;
      settings.flyCameraMoveY = ((flyCameraKeys.has("w") ? 1 : 0) -
        (flyCameraKeys.has("s") ? 1 : 0)) * speed;
      flyCameraFrame = requestAnimationFrame(flyCameraLoop);
    }

    document.addEventListener("keydown", event => {
      if (event.code === "F4") {
        event.preventDefault();
        event.stopImmediatePropagation();
        setFlyCameraEnabled(!settings.flyCameraEnabled);
        return;
      }
      if (event.code === "F3") {
        event.preventDefault();
        event.stopImmediatePropagation();
        setFreecamEnabled(!freecam.enabled);
        const checkbox = document.getElementById("stickman-freecam-checkbox");
        if (checkbox) checkbox.checked = freecam.enabled;
        return;
      }
      if (isTypingTarget(event.target)) return;
      const key = event.key.toLowerCase();
      if (settings.flyCameraEnabled && ["w", "a", "s", "d", "shift"].includes(key)) {
        flyCameraKeys.add(key);
        event.preventDefault();
        event.stopImmediatePropagation();
        return;
      }
      if (!freecam.enabled) return;
      if (["w", "a", "s", "d", "q", "e", "shift"].includes(key)) {
        freecam.keys.add(key);
        event.preventDefault();
        event.stopImmediatePropagation();
      }
    }, true);

    document.addEventListener("keyup", event => {
      const key = event.key.toLowerCase();
      if (flyCameraKeys.has(key)) {
        flyCameraKeys.delete(key);
        event.preventDefault();
        event.stopImmediatePropagation();
      }
      if (freecam.keys.has(key)) {
        freecam.keys.delete(key);
        event.preventDefault();
        event.stopImmediatePropagation();
      }
    }, true);

    function addOption(labelText, settingName, onChange) {
      const label = document.createElement("label");
      const input = document.createElement("input");
      const text = document.createElement("span");

      input.type = "checkbox";
      input.checked = Boolean(settings[settingName]);
      text.textContent = labelText;
      if (settingName === "freecamEnabled") input.id = "stickman-freecam-checkbox";

      input.addEventListener("change", () => {
        settings[settingName] = input.checked;
        if (onChange) onChange(input.checked);
      });

      label.append(input, text);
      panel.appendChild(label);
    }

    addOption("Remove velocity caps (hooks + bouncers)", "removeVelocityCap");
    addOption("Trace hooked circle path", "traceHookPath");
    addOption("Unlock all character skins", "unlockAllSkins");
    addOption("Disable out-of-bounds fail reset (R to respawn)", "noFail");
    addOption("3D freecam (orbit the game viewport)", "freecamEnabled", setFreecamEnabled);
    addOption("Camera explicitly tracks the stickman", "trackStickmanCamera");
    addOption("Hitbox debug view (all objects + out-of-bounds limits)", "hitboxDebug");
    addOption("Fly camera (F4, WASD, Shift, mouse wheel)", "flyCameraEnabled", setFlyCameraEnabled);
    const flyCameraInput = panel.querySelectorAll('input[type="checkbox"]')[panel.querySelectorAll('input[type="checkbox"]').length - 1];
    if (flyCameraInput) flyCameraInput.id = "stickman-fly-camera-checkbox";
    addOption("Show the entire map (fixed wide view)", "showWholeMap");
    const wholeMapInput = panel.querySelectorAll('input[type="checkbox"]')[panel.querySelectorAll('input[type="checkbox"]').length - 1];
    if (wholeMapInput) wholeMapInput.id = "stickman-show-whole-map-checkbox";

    function addRange(labelText, settingName, min, max, step, format) {
      const group = document.createElement("div");
      const label = document.createElement("label");
      const value = document.createElement("output");
      const input = document.createElement("input");
      const id = "stickman-mod-" + settingName;

      group.className = "mod-range";
      label.htmlFor = id;
      label.textContent = labelText;
      value.textContent = format(settings[settingName]);
      input.id = id;
      input.type = "range";
      input.min = String(min);
      input.max = String(max);
      input.step = String(step);
      input.value = String(settings[settingName]);

      input.addEventListener("input", () => {
        settings[settingName] = Number(input.value);
        value.textContent = format(settings[settingName]);
      });

      if (settingName === "cameraSmoothing") {
        const trackingToggle = panel.querySelector('input[type="checkbox"]');
        const updateAvailability = () => {
          const enabled = Boolean(settings.trackStickmanCamera);
          input.disabled = !enabled;
          group.style.opacity = enabled ? "1" : ".45";
          value.textContent = format(settings[settingName]);
        };
        const trackInput = Array.from(panel.querySelectorAll('input[type="checkbox"]'))
          .find(candidate => candidate.parentElement.textContent.includes("Camera explicitly tracks"));
        if (trackInput) trackInput.addEventListener("change", updateAvailability);
        updateAvailability();
      }

      label.appendChild(value);
      group.append(label, input);
      panel.appendChild(group);
    }

    addRange("Gravity strength", "gravityMultiplier", 0, 2.5, 0.05, value => value.toFixed(2) + "x");
    addRange("Bouncer strength", "bounceMultiplier", 0, 3, 0.05, value => value.toFixed(2) + "x");
    addRange("Release launch boost", "releaseBoost", 1, 5, 0.1, value => value.toFixed(1) + "x");
    addRange("Camera smoothing", "cameraSmoothing", 0, 20, 1, value => value.toFixed(0) + " / 20");

    const resetCamera = document.createElement("button");
    resetCamera.id = "stickman-freecam-reset";
    resetCamera.type = "button";
    resetCamera.textContent = "Reset freecam view";
    resetCamera.addEventListener("click", resetFreecam);
    panel.appendChild(resetCamera);

    freecamHelp = document.createElement("output");
    freecamHelp.id = "stickman-freecam-help";
    freecamHelp.hidden = true;
    const touchControlsAvailable = window.matchMedia && window.matchMedia("(pointer: coarse)").matches;
    freecamHelp.textContent = touchControlsAvailable
      ? "3D FREECAM  |  Drag: orbit  |  Pinch: zoom  |  Two fingers: pan  |  Reset in MODS"
      : "3D FREECAM  |  Right-drag: orbit  |  Wheel: zoom  |  WASD: pan  |  Q/E: roll  |  F3: toggle";
    document.body.appendChild(freecamHelp);

    const hint = document.createElement("p");
    hint.className = "hint";
    hint.textContent = touchControlsAvailable
      ? "Physics changes apply immediately. No-fail disables automatic fall resets; press R to respawn. 3D freecam: drag to orbit, pinch to zoom, two fingers to pan. Fly camera is controlled with its MODS checkbox."
      : "Physics changes apply immediately. No-fail disables automatic fall resets; press R to respawn. 3D freecam: F3, right-drag to orbit, wheel to zoom. Fly camera: F4, WASD to move, Shift to move faster, wheel to zoom. F2 opens this menu.";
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
