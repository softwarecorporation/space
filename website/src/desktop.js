const display = document.querySelector("#display");
const canvas = display.querySelector("canvas");
const startup = document.querySelector("#startup");
const message = document.querySelector("#message");
const restart = startup.querySelector("button");
const hint = document.querySelector("#hint");
let vm;

function stop(text) {
  clearTimeout(timeout);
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
    if (!event.isPrimary) return;
    const rect = canvas.getBoundingClientRect();
    const tx = Math.max(0, Math.min(canvas.width - 1, Math.floor((event.clientX - rect.left) * canvas.width / rect.width)));
    const ty = Math.max(0, Math.min(canvas.height - 1, Math.floor((event.clientY - rect.top) * canvas.height / rect.height)));
    while (x !== tx || y !== ty) {
      const dx = Math.max(-127, Math.min(127, tx - x));
      const dy = Math.max(-127, Math.min(127, ty - y));
      vm.bus.send("mouse-delta", [dx, -dy]);
      x += dx;
      y += dy;
    }
  }
  canvas.onpointermove = move;
  canvas.onpointerdown = event => {
    if (!event.isPrimary || event.button !== 0) return;
    canvas.focus();
    canvas.setPointerCapture(event.pointerId);
    move(event);
    vm.bus.send("mouse-click", [true, false, false]);
  };
  canvas.onlostpointercapture = () => vm.bus.send("mouse-click", [false, false, false]);
  if (document.activeElement === document.body) canvas.focus();
}

async function boot() {
  const { V86 } = await import("/v64/libv86.mjs");
  vm = new V86({
    wasm_path: "/v64/v86.wasm",
    multiboot: { url: "/v64/standard.bin" },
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
  vm.add_listener("serial0-output-byte", byte => {
    if (byte === 13) return;
    if (byte === 10) {
      if (line === "desktop-sci: frame ready") {
        clearTimeout(timeout);
        window.removeEventListener("unhandledrejection", bootError);
        startup.hidden = true;
        display.hidden = false;
        connectInput();
      } else if (line === "desktop-sci: exited") {
        stop("Desktop closed.");
      }
      line = "";
      return;
    }
    line += String.fromCharCode(byte);
    if (!launched && line === "space> ") {
      launched = true;
      message.textContent = "Starting Orbit…";
      vm.serial0_send("desktop orbit\n");
    }
  });
}

boot().catch(() => stop("Could not load Space."));
