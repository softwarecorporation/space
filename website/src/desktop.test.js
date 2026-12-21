import { expect, mock, test } from "bun:test";

test("present completed frames, preserve drag endpoints and deliver Set 1 keys after clicks", async () => {
  const { document, window } = globalThis;
  const canvas = {
    width: 1920, height: 1080,
    getBoundingClientRect: () => ({ left: 0, top: 0, width: 960, height: 540 }),
    focus() { this.onfocus(); }, blur() { this.onblur(); },
    setPointerCapture() {},
  };
  const display = { hidden: true, querySelector: () => canvas };
  const startup = { querySelector: () => ({}) };
  const getContext = mock(() => null);
  globalThis.document = {
    querySelector: id => ({ "#display": display, "#startup": startup })[id] ?? {},
    createElement: () => ({ getContext }),
  };
  globalThis.window = new EventTarget();
  const events = [];
  const mouse_buffer = { length: 0 };
  const kbd_buffer = { length: 0 };
  let output;
  const vga = {
    svga_enabled: true, svga_bpp: 32, svga_offset: 0,
    svga_width: 1920, svga_height: 1080, svga_memory: { length: 16 << 20 },
  };
  class Guest {
    v86 = { cpu: { devices: { vga, ps2: { mouse_buffer, kbd_buffer } } } };
    screen_adapter = { pause: () => events.push("pause"), update_graphical: () => events.push("paint") };
    bus = { send: (name, data) => events.push([name].concat(data)) };
    serial0_send(command) { events.push(command); }
    add_listener(name, callback) {
      if (name === "serial0-output-byte") output = text => {
        for (const char of text) callback(char.charCodeAt(0));
      };
    }
  }
  mock.module("/v64/libv86.mjs", () => ({ V86: Guest }));
  try {
    await import("./desktop.js");
    await Bun.sleep(0);
    output("space> desktop orbit host-pointer\r\ndesktop-sci: ready mode=orbit\r\n");
    expect(events).toEqual(["pause", "desktop orbit host-pointer\n"]);
    expect(display.hidden).toBe(true);
    expect(getContext).not.toHaveBeenCalled();
    output("desktop-sci: frame ready\r\n");
    expect(getContext).toHaveBeenCalledWith("webgl2", expect.anything());
    expect(display.hidden).toBe(false);
    expect(events.pop()).toBe("paint");
    events.length = 0;
    output("desktop-sci: motion anim=1 appdraw=0\r\ndesktop-sci: motion anim=0 appdraw=0");
    expect(events).toEqual(["paint"]);
    output("\r\n");
    expect(events).toEqual(["paint", "paint"]);
    events.length = 0;
    const pointer = clientX => ({ pointerId: 1, isPrimary: true, button: 0, clientX, clientY: 270 + (clientX - 480) / 5 });
    canvas.onpointerdown(pointer(480));
    for (const x of [485, 490, 495]) canvas.onpointermove(pointer(x));
    output("desktop-sci: frame done m=0");
    expect(events).toEqual([["mouse-click", true, false, false], ["mouse-delta", 10, -2]]);
    output("\r\n");
    expect(events.slice(-2)).toEqual(["paint", ["mouse-delta", 20, -4]]);
    canvas.onpointermove(pointer(500));
    canvas.onpointerup(pointer(510));
    expect(events.at(-1)).toEqual(["mouse-click", false, false, false]);
    canvas.onlostpointercapture(pointer(510));
    output("desktop-sci: frame done m=0\r\n");
    expect(events.slice(-3)).toEqual([["mouse-delta", 30, -6], ["mouse-click", false, false, false], "paint"]);
    expect(getContext).toHaveBeenCalledTimes(1);
    const codes = (...bytes) => bytes.map(sc => ["keyboard-code", sc]);
    const key = (key, code, options = {}) => {
      const event = Object.assign(new Event("keydown", { cancelable: true }), { key, code, ...options });
      canvas.onkeydown(event);
      expect(event.defaultPrevented).toBe(true);
    };
    events.length = 0;
    mouse_buffer.length = 3;
    key("?", "Slash");
    key("ArrowLeft", "ArrowLeft");
    key("Enter", "NumpadEnter");
    canvas.onpointerdown(pointer(510));
    canvas.onpointercancel(pointer(510));
    expect(events).toEqual([]);
    mouse_buffer.length = 0;
    output("desktop-sci: frame done m=0\r\n");
    expect(events).toEqual([
      "paint", ...codes(0x2a, 0x35, 0xb5, 0xaa, 0xe0, 0x4b, 0xe0, 0xcb, 0x1c, 0x9c),
      ["mouse-click", true, false, false], ["mouse-click", false, false, false],
    ]);
    events.length = 0;
    kbd_buffer.length = 1024;
    key('"', "Digit2");
    key("\\", "Backslash");
    key("z", "KeyY");
    key("z", "KeyY", { repeat: true });
    expect(events).toEqual([]);
    kbd_buffer.length = 0;
    output("desktop-sci: frame done m=0\r\n");
    expect(events).toEqual(["paint", ...codes(42, 40, 168, 170, 43, 171, 44, 172, 44, 172)]);
    events.length = 0;
    key("Control", "ControlLeft", { ctrlKey: true });
    key("F8", "F8");
    expect(events).toEqual(codes(0x1d, 0x9d));
  } finally {
    globalThis.document = document;
    globalThis.window = window;
  }
});

test("Ctrl+Q and Return to Orbit reuse one guest, terminal and scanout", async () => {
  const { document, window, ResizeObserver } = globalThis;
  const canvas = { width: 800, height: 450, focus() {}, blur() { this.onblur(); } };
  const display = { hidden: true, querySelector: () => canvas, append: mock() };
  const serial = { hidden: true }, toggle = {};
  const mounts = { "#display": display, "#serial": serial, "#switch-view": toggle, "#startup": { querySelector: () => ({}) } };
  const draw = mock();
  const gl = new Proxy({ createProgram: () => ({}), getProgramParameter: () => true, drawArrays: draw }, {
    get: (target, prop) => target[prop] ?? (() => {}),
  });
  gl.getError = () => gl.NO_ERROR;
  gl.NO_ERROR = 0;
  globalThis.document = {
    querySelector: id => mounts[id] ?? {},
    createElement: () => ({ getContext: () => gl, setAttribute() {} }),
  };
  globalThis.window = new EventTarget();
  globalThis.ResizeObserver = class { observe() {} };
  const sent = [], input = [], received = [];
  let output;
  const vga = {
    svga_enabled: true, svga_bpp: 32, svga_offset: 0,
    svga_width: 800, svga_height: 450, svga_memory: new Uint8Array(800 * 450 * 4),
  };
  class Guest {
    v86 = { cpu: { devices: { vga, ps2: {} } } };
    screen_adapter = { pause() {} };
    serial0_send(data) { sent.push(data); }
    serial_send_bytes(port, bytes) { sent.push([port, new TextDecoder().decode(bytes)]); }
    add_listener(name, callback) {
      if (name === "serial0-output-byte") output = text => new TextEncoder().encode(text).forEach(callback);
    }
  }
  class Terminal {
    open() {} focus() {} attachCustomKeyEventHandler() {}
    onData(fn) { input.push(fn); }
    write(bytes) { received.push(new TextDecoder().decode(bytes)); }
  }
  mock.module("/v64/libv86.mjs", () => ({ V86: Guest }));
  mock.module("@xterm/xterm", () => ({ Terminal }));
  try {
    await import("./desktop.js?serial");
    await Bun.sleep(0);
    const launch = "desktop orbit host-pointer\n";
    const ready = `${launch}desktop-sci: ready mode=orbit\ndesktop-sci: frame ready\n`;
    output(`space> ${ready}`);
    expect(sent.splice(0)).toEqual([launch]);
    for (let i = 0; i < 2; i++) {
      if (i === 0) canvas.onkeydown({ ctrlKey: true, key: "q", preventDefault() {} });
      else toggle.onclick();
      expect(sent.splice(0)).toEqual(["\x11"]);
      output("desktop-sci: exited\nspace> ");
      expect(display.hidden).toBe(true);
      expect(serial.hidden).toBe(false);
      expect(toggle.disabled).toBe(false);
      expect(input).toHaveLength(1);
      input[0]("runapp notes\r");
      expect(toggle.disabled).toBe(true);
      output("runapp notes\n\x1b[24;1Hnotes.txt");
      await Promise.resolve();
      expect(received.at(-1)).toBe("space> runapp notes\n\x1b[24;1Hnotes.txt");
      input[0]("\x13\x11");
      output("\nspace> ");
      toggle.onclick();
      output(ready);
      input[0]("ignored while hidden");
      expect(sent.splice(0)).toEqual([[0, "runapp notes\r"], [0, "\x13\x11"], launch]);
      expect(display.hidden).toBe(false);
      expect(serial.hidden).toBe(true);
      expect(display.append).toHaveBeenCalledTimes(1);
      expect(draw).toHaveBeenCalledTimes(i + 2);
      await Promise.resolve();
    }
  } finally {
    Object.assign(globalThis, { document, window, ResizeObserver });
  }
});
