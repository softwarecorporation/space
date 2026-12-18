import { expect, mock, test } from "bun:test";

test("present only completed desktop frames and preserve the final drag position", async () => {
  const { document, window } = globalThis;
  const canvas = {
    width: 1920, height: 1080,
    getBoundingClientRect: () => ({ left: 0, top: 0, width: 960, height: 540 }),
    focus() {}, setPointerCapture() {}, hasPointerCapture: () => true,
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
  let output;
  const vga = {
    svga_enabled: true, svga_bpp: 32, svga_offset: 0,
    svga_width: 1920, svga_height: 1080, svga_memory: { length: 16 << 20 },
  };
  class Guest {
    v86 = { cpu: { devices: { vga } } };
    screen_adapter = { pause: () => events.push("pause"), update_graphical: () => events.push("paint") };
    bus = { send: (name, data) => events.push([name, ...data]) };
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
    const pointer = clientX => ({ isPrimary: true, button: 0, clientX, clientY: 270 + (clientX - 480) / 5 });
    canvas.onpointerdown(pointer(480));
    for (const x of [485, 490, 495]) canvas.onpointermove(pointer(x));
    output("desktop-sci: frame done m=0");
    expect(events).toEqual([["mouse-click", true, false, false], ["mouse-delta", 10, -2]]);
    output("\r\n");
    expect(events.slice(-2)).toEqual(["paint", ["mouse-delta", 20, -4]]);
    canvas.onpointermove(pointer(500));
    canvas.onpointerup(pointer(510));
    canvas.onlostpointercapture(pointer(510));
    output("desktop-sci: frame done m=0\r\n");
    expect(events.slice(-3)).toEqual([["mouse-delta", 30, -6], ["mouse-click", false, false, false], "paint"]);
    expect(getContext).toHaveBeenCalledTimes(1);
  } finally {
    globalThis.document = document;
    globalThis.window = window;
  }
});
