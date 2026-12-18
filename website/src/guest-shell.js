export const launchOrbit = "desktop orbit host-pointer\n";

export function createShell(vm, mount, toggle) {
  // Initialize xterm's DOM and canvas probes only on the first desktop exit.
  const { Terminal } = require("@xterm/xterm");
  // Notes uses absolute ANSI addresses through row 24. Fit the cells rather
  // than changing the guest's grid (COM1 has no window-size negotiation).
  const terminal = new Terminal({ cols: 80, rows: 24, fontFamily: "GeistMono, monospace", convertEol: true });
  const observer = new ResizeObserver(([{ contentRect }]) => {
    const size = Math.floor(Math.min((contentRect.width - 20) / 50, contentRect.height / 34));
    terminal.options.fontSize = Math.max(8, Math.min(18, size));
  });
  terminal.open(mount);
  observer.observe(mount.parentElement);
  const encoder = new TextEncoder();
  terminal.onData(data => {
    if (mount.hidden) return;
    // Never append a desktop command to a partial line or a running editor.
    toggle.disabled = true;
    vm.serial_send_bytes(0, encoder.encode(data));
  });
  terminal.attachCustomKeyEventHandler(event => {
    if (event.key !== "F8") return true;
    terminal.blur();
    return false;
  });

  // Batch each emulator burst, preserving UTF-8, escape sequences and prompts
  // that don't end in a newline.
  const bytes = [];
  return {
    show() {
      terminal.focus();
      toggle.textContent = "Return to Orbit";
      toggle.disabled = true;
      toggle.onclick = () => {
        toggle.disabled = true;
        terminal.focus();
        vm.serial0_send(launchOrbit);
      };
    },
    write(byte) {
      bytes.push(byte);
      if (bytes.length === 1) queueMicrotask(() => {
        terminal.write(Uint8Array.from(bytes));
        bytes.length = 0;
      });
    },
  };
}
