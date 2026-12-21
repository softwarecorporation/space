import { createShell, launchOrbit } from "./guest-shell.js";

const display = document.querySelector("#display");
const canvas = display.querySelector("canvas");
const serial = document.querySelector("#serial");
const toggle = document.querySelector("#switch-view");
const startup = document.querySelector("#startup");
const message = document.querySelector("#message");
const restart = startup.querySelector("button");
const hint = document.querySelector("#hint");
let vm;
let hoverTimer;

function stop(text) {
  clearTimeout(timeout);
  clearTimeout(hoverTimer);
  window.removeEventListener("unhandledrejection", bootError);
  canvas.blur();
  vm?.stop();
  display.hidden = true;
  startup.hidden = false;
  message.textContent = text;
  restart.hidden = false;
  restart.focus();
  hint.textContent = "Restarting clears temporary files";
}

restart.onclick = () => location.reload();
const timeout = setTimeout(() => stop("Space took too long to start."), 90000);
const bootError = () => stop("Space could not run in this browser.");
window.addEventListener("unhandledrejection", bootError);

// The guest uses US Set 1. Translate the character, not the physical key:
// a browser can produce shifted punctuation without a separate Shift event.
const plain = "  1234567890-=  qwertyuiop[]  asdfghjkl;'` \\zxcvbnm,./";
const shifted = '  !@#$%^&*()_+  QWERTYUIOP{}  ASDFGHJKL:"~ |ZXCVBNM<>?';
const special = new Map(Object.entries({
  Escape: 1, Backspace: 14, Tab: 15, Enter: 28, " ": 57, F1: 59, F5: 63,
  Home: 0xe047, ArrowUp: 0xe048, ArrowLeft: 0xe04b, ArrowRight: 0xe04d,
  End: 0xe04f, ArrowDown: 0xe050, Delete: 0xe053,
}));

function connectInput() {
  // v86 prioritizes keyboard bytes even in the middle of a mouse packet.
  // Keep typing behind the click that gives a window focus, and don't let
  // subsequent clicks jump ahead of those deferred keys.
  const ps2 = vm.v86.cpu.devices.ps2;
  const pending = [];
  function flush() {
    while (pending.length) {
      const [name, data] = pending[0];
      // Both rings hold 1024 bytes. Never overwrite an unread make/break
      // or split a three-byte mouse packet at the end of a burst.
      if (name === "keyboard-code") {
        if (ps2.mouse_buffer.length || ps2.kbd_buffer.length >= 1024) break;
      } else if (ps2.mouse_buffer.length > 1021) break;
      pending.shift();
      vm.bus.send(name, data);
    }
  }
  function send(name, data) {
    pending.push([name, data]);
    flush();
  }
  function scan(code) {
    if (code > 255) send("keyboard-code", 0xe0);
    send("keyboard-code", code & 255);
  }
  let ctrl = false, meta = false;
  function modifiers(control, superKey) {
    if (ctrl !== control) scan(control ? 0x1d : 0x9d);
    if (meta !== superKey) scan(superKey ? 0xe05b : 0xe0db);
    ctrl = control;
    meta = superKey;
  }
  window.onblur = () => modifiers(false, false);
  canvas.onfocus = () => {
    hint.textContent = "Tab: apps · F8: release keyboard · Temporary files";
  };
  canvas.onblur = () => {
    modifiers(false, false);
    hint.textContent = "Click the desktop to use the keyboard";
  };
  canvas.onkeyup = event => modifiers(!!event.ctrlKey, !!event.metaKey);
  canvas.onkeydown = event => {
    if (event.isComposing) return;
    event.preventDefault();
    if (event.key === "F8") {
      canvas.blur();
    } else if (event.ctrlKey && event.key === "q") {
      // The serial shortcut also works when browser focus changes.
      vm.serial0_send("\x11");
    } else {
      modifiers(!!event.ctrlKey, !!event.metaKey);
      let code = special.get(event.key);
      let shift = false;
      if (!code && event.key.length === 1) {
        code = plain.indexOf(event.key);
        if (code < 0) {
          code = shifted.indexOf(event.key);
          shift = true;
        }
      }
      if (!code || code < 0) return;
      if (shift) scan(0x2a);
      scan(code);
      scan(code | 0x80);
      if (shift) scan(0xaa);
    }
  };

  // Space starts the PS/2 pointer at the centre. Keep each signed delta
  // within one packet even when a touch jumps across the whole screen.
  let x = canvas.width >> 1, y = canvas.height >> 1;
  function move(event) {
    const rect = canvas.getBoundingClientRect();
    const tx = Math.max(0, Math.min(canvas.width - 1, Math.floor((event.clientX - rect.left) * canvas.width / rect.width)));
    const ty = Math.max(0, Math.min(canvas.height - 1, Math.floor((event.clientY - rect.top) * canvas.height / rect.height)));
    if (x === tx && y === ty) return false;
    while (x !== tx || y !== ty) {
      const dx = Math.max(-127, Math.min(127, tx - x));
      const dy = Math.max(-127, Math.min(127, ty - y));
      send("mouse-delta", [dx, -dy]);
      x += dx;
      y += dy;
    }
    return true;
  }
  // Hover can wait for the pointer to settle. During a drag only the latest
  // position matters, but a button transition must never overtake its move.
  let pendingDrag;
  let draggingFrame = false;
  let pressed = null;
  canvas.onpointermove = event => {
    if (!event.isPrimary) return;
    clearTimeout(hoverTimer);
    if (pressed === event.pointerId) {
      if (draggingFrame) pendingDrag = event;
      else draggingFrame = move(event);
    } else {
      hoverTimer = setTimeout(() => move(event), 75);
    }
  };
  canvas.onpointerdown = event => {
    if (!event.isPrimary || event.button !== 0 || pressed !== null) return;
    clearTimeout(hoverTimer);
    canvas.focus();
    canvas.setPointerCapture(event.pointerId);
    pressed = event.pointerId;
    move(event);
    send("mouse-click", [true, false, false]);
  };
  function release(event) {
    if (pressed !== event.pointerId) return;
    pressed = null;
    pendingDrag = null;
    draggingFrame = false;
    send("mouse-click", [false, false, false]);
  }
  canvas.onpointerup = event => {
    if (pressed === event.pointerId) move(event);
    release(event);
  };
  canvas.onpointercancel = canvas.onlostpointercapture = release;
  if (document.activeElement === document.body) canvas.focus();
  return () => {
    flush();
    draggingFrame = !!pendingDrag && move(pendingDrag);
    pendingDrag = null;
  };
}

// The pinned v86 adapter normally converts BGRX to RGBA in Wasm before
// putImageData. Sample its linear scanout directly on completed frames only.
function createScanout(vga) {
  const { width, height } = canvas;
  const compatible = () => vga?.svga_enabled && vga.svga_bpp === 32 &&
    vga.svga_width === width && vga.svga_height === height &&
    vga.svga_offset === 0 && vga.svga_memory?.length >= width * height * 4;
  if (!compatible()) return;

  const output = document.createElement("canvas");
  output.width = width;
  output.height = height;
  const gl = output.getContext("webgl2", {
    alpha: false, antialias: false, depth: false, failIfMajorPerformanceCaveat: true,
  });
  if (!gl) return;

  const program = gl.createProgram();
  if (!program) return;
  function attach(type, source) {
    const shader = gl.createShader(type);
    if (!shader) return;
    gl.shaderSource(shader, source);
    gl.compileShader(shader);
    gl.attachShader(program, shader);
    gl.deleteShader(shader);
  }
  attach(gl.VERTEX_SHADER, `#version 300 es
    void main() {
      vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);
      gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);
    }`);
  attach(gl.FRAGMENT_SHADER, `#version 300 es
    precision highp float;
    uniform highp sampler2D screen;
    out vec4 color;
    void main() {
      ivec2 p = ivec2(gl_FragCoord.xy);
      p.y = textureSize(screen, 0).y - 1 - p.y;
      color = vec4(texelFetch(screen, p, 0).bgr, 1.0);
    }`);
  gl.linkProgram(program);
  if (!gl.getProgramParameter(program, gl.LINK_STATUS)) return;
  gl.useProgram(program);
  gl.bindTexture(gl.TEXTURE_2D, gl.createTexture());
  gl.texStorage2D(gl.TEXTURE_2D, 1, gl.RGBA8, width, height);
  if (gl.getError() !== gl.NO_ERROR) return;

  // Keep v86's 2D canvas as the focus and pointer target, including on loss.
  output.setAttribute("aria-hidden", "true");
  display.append(output);
  return () => {
    if (!compatible() || gl.isContextLost()) {
      output.remove();
      return false;
    }
    // v86 recreates the view when the Wasm memory grows.
    gl.texSubImage2D(gl.TEXTURE_2D, 0, 0, 0, width, height, gl.RGBA, gl.UNSIGNED_BYTE,
      vga.svga_memory.subarray(0, width * height * 4));
    gl.drawArrays(gl.TRIANGLES, 0, 3);
    return true;
  };
}

async function boot() {
  const { V86 } = await import("/v64/libv86.mjs");
  vm = new V86({
    wasm_path: "/v64/v86.wasm",
    multiboot: { url: "/v64/standard.bin" + new URL(import.meta.url).search },
    memory_size: 256 << 20,
    vga_memory_size: 16 << 20,
    screen_container: display,
    disable_speaker: true,
    disable_keyboard: true,
    disable_mouse: true,
    autostart: true,
  });
  vm.add_listener("download-error", bootError);
  vm.add_listener("emulator-ready", () => {
    message.textContent = "Booting Space…";
  });
  let line = "";
  let view = "boot";
  let shell;
  let flushInput;
  let scanout;
  function present() {
    if (scanout?.()) return;
    scanout = undefined;
    vm.screen_adapter.update_graphical();
  }
  vm.add_listener("serial0-output-byte", byte => {
    if (shell && view !== "desktop") shell.write(byte);
    if (byte === 13) return;
    if (byte === 10) {
      if (view === "shell" && /^desktop-sci: ready mode=(orbit|alpenglowed)$/.test(line)) {
        view = "starting";
      } else if (view === "starting" && line === "desktop-sci: frame ready") {
        clearTimeout(timeout);
        window.removeEventListener("unhandledrejection", bootError);
        // Repaint the same overlay before revealing it. present() also
        // handles a WebGL context lost while the shell was visible.
        scanout ??= createScanout(vm.v86?.cpu?.devices?.vga);
        present();
        view = "desktop";
        serial.hidden = true;
        startup.hidden = true;
        display.hidden = false;
        toggle.hidden = false;
        toggle.disabled = false;
        toggle.textContent = "Shell (Ctrl+Q)";
        toggle.onclick = () => {
          toggle.disabled = true;
          vm.serial0_send("\x11");
        };
        flushInput = connectInput();
        if (shell) canvas.focus();
      } else if (view === "desktop" && (line.startsWith("desktop-sci: frame done ") || line.startsWith("desktop-sci: motion anim="))) {
        present();
        flushInput();
      } else if ((view === "desktop" || view === "starting") && line === "desktop-sci: exited") {
        clearTimeout(timeout);
        clearTimeout(hoverTimer);
        window.removeEventListener("unhandledrejection", bootError);
        canvas.blur();
        startup.hidden = true;
        toggle.hidden = false;
        display.hidden = true;
        serial.hidden = false;
        view = "shell";
        shell ??= createShell(vm, serial, toggle);
        shell.show();
        hint.textContent = "Try fetch, apps, wc README.md or vro notes.txt · F8: release keyboard";
      }
      line = "";
      return;
    }
    // An ANSI application can redraw indefinitely without a line feed.
    if (line.length < 64) line += String.fromCharCode(byte);
    if (shell && view !== "desktop" && line === "space> ") {
      view = "shell";
      toggle.disabled = false;
    } else if (view === "shell" && !toggle.disabled) {
      toggle.disabled = true;
    } else if (view === "boot" && line === "space> ") {
      view = "starting";
      // The guest paints directly into VGA memory. Stop v86's independent
      // animation-frame sampler before the first wallpaper pass.
      vm.screen_adapter.pause();
      message.textContent = "Starting Orbit…";
      vm.serial0_send(launchOrbit);
    }
  });
}

boot().catch(() => stop("Could not load Space."));
