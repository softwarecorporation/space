const display = document.querySelector("#display");
const canvas = display.querySelector("canvas");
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
  vm?.keyboard_set_status(false);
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

function connectInput() {
  canvas.onfocus = () => {
    vm.keyboard_set_status(true);
    hint.textContent = "Tab: apps · F8: release keyboard · Temporary files";
  };
  canvas.onblur = () => {
    vm.keyboard_set_status(false);
    hint.textContent = "Click the desktop to use the keyboard";
  };
  window.addEventListener("keydown", event => {
    if (event.target !== canvas) return;
    if (event.key === "F8") {
      event.preventDefault();
      event.stopImmediatePropagation();
      canvas.blur();
    } else if (event.ctrlKey && event.key === "q") {
      // The desktop reads its exit request from COM1, not the PS/2 queue.
      event.preventDefault();
      event.stopImmediatePropagation();
      vm.serial0_send("\x11");
    }
  }, true);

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
      vm.bus.send("mouse-delta", [dx, -dy]);
      x += dx;
      y += dy;
    }
    return true;
  }
  // Hover can wait for the pointer to settle. During a drag only the latest
  // position matters, but a button transition must never overtake its move.
  let pendingDrag;
  let draggingFrame = false;
  canvas.onpointermove = event => {
    if (!event.isPrimary) return;
    clearTimeout(hoverTimer);
    if (canvas.hasPointerCapture(event.pointerId)) {
      if (draggingFrame) pendingDrag = event;
      else draggingFrame = move(event);
    } else {
      hoverTimer = setTimeout(() => move(event), 75);
    }
  };
  canvas.onpointerdown = event => {
    if (!event.isPrimary || event.button !== 0) return;
    clearTimeout(hoverTimer);
    canvas.focus();
    canvas.setPointerCapture(event.pointerId);
    move(event);
    vm.bus.send("mouse-click", [true, false, false]);
  };
  canvas.onpointerup = event => {
    if (canvas.hasPointerCapture(event.pointerId)) move(event);
  };
  canvas.onlostpointercapture = event => {
    if (!event.isPrimary) return;
    pendingDrag = null;
    draggingFrame = false;
    vm.bus.send("mouse-click", [false, false, false]);
  };
  if (document.activeElement === document.body) canvas.focus();
  return () => {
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
    disable_mouse: true,
    autostart: true,
  });
  vm.add_listener("download-error", bootError);
  vm.add_listener("emulator-ready", () => {
    vm.keyboard_set_status(false);
    message.textContent = "Booting Space…";
  });
  let line = "";
  let launched = false;
  let flushDrag;
  let scanout;
  function present() {
    if (scanout?.()) return;
    scanout = undefined;
    vm.screen_adapter.update_graphical();
  }
  vm.add_listener("serial0-output-byte", byte => {
    if (byte === 13) return;
    if (byte === 10) {
      if (line === "desktop-sci: frame ready") {
        clearTimeout(timeout);
        window.removeEventListener("unhandledrejection", bootError);
        scanout = createScanout(vm.v86?.cpu?.devices?.vga);
        present();
        startup.hidden = true;
        display.hidden = false;
        flushDrag = connectInput();
      } else if (line.startsWith("desktop-sci: frame done ")) {
        present();
        flushDrag();
      } else if (line === "desktop-sci: exited") {
        stop("Desktop closed.");
      }
      line = "";
      return;
    }
    line += String.fromCharCode(byte);
    if (!launched && line === "space> ") {
      launched = true;
      // The guest paints directly into VGA memory. Stop v86's independent
      // animation-frame sampler before the first wallpaper pass.
      vm.screen_adapter.pause();
      message.textContent = "Starting Orbit…";
      vm.serial0_send("desktop orbit host-pointer\n");
    }
  });
}

boot().catch(() => stop("Could not load Space."));
