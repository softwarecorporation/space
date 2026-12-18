import { describe, expect, test } from "bun:test";
import { createBunServer } from "@tschk/moonshine-deploy-bun";
import { tryServeStatic } from "@tschk/moonshine-server";
import { resolve } from "node:path";
import { buildSite } from "../src/build";
import { renderResponse } from "../src/document";

const outDir = resolve(import.meta.dir, "..", "dist");
const staticDir = await buildSite(outDir);

async function handler(request: Request): Promise<Response> {
  const url = new URL(request.url);
  const pathname = url.pathname.replace(/\/+$/, "") || "/";

  if (pathname === "/") {
    return renderResponse(request);
  }

  if (request.method === "GET" || request.method === "HEAD") {
    const staticRes = await tryServeStatic(staticDir, pathname);
    if (staticRes) return staticRes;
  }

  return new Response("Not Found", { status: 404 });
}

describe("space site", () => {
  test("GET / returns 200 with HTML", async () => {
    const server = createBunServer({ fetch: handler, port: 0, staticDir });
    try {
      const res = await fetch(`${server.url.origin}/`);
      expect(res.status).toBe(200);
      expect(res.headers.get("content-type")).toContain("text/html");
      const html = await res.text();
      expect(html).toContain("<!DOCTYPE html>");
      expect(html).toContain('<html lang="en">');
      expect(html).toContain("<title>Space 0.1.0</title>");
      expect(html).toContain("Orbit and Alpenglowed");
      expect(html).toContain("13 windowed apps");
      expect(html).toContain("SpaciousFS");
      expect(html).toBe(await Bun.file(resolve(outDir, "index.html")).text());
      expect(html).not.toContain("/console");
      expect(html).not.toContain("/shell.js");
      const desktop = html.match(/src="(\/desktop\.js\?v=[a-f0-9]{16})"/)?.[1];
      expect(desktop).toBeDefined();
      expect(html).toContain('<canvas');
      expect(html).not.toContain('<img');
      expect(html).toMatch(/href="https:\/\/github.com\/softwarecorporation\/space"[^>]*>softwarecorporation\/space<\/a>/);
      expect(html).toContain(".xterm-screen");
      for (const id of ["display", "serial", "switch-view", "startup", "message", "hint"]) {
        expect(html).toContain(`id="${id}"`);
      }
      const entry = await (await fetch(`${server.url.origin}${desktop}`)).text();
      expect(entry).toContain("desktop orbit host-pointer");
      expect(entry).toContain("xterm-helper-textarea");
      for (const asset of ["libv86.mjs", "v86.wasm", "standard.bin"]) {
        expect(entry).toContain(`/v64/${asset}`);
      }
      expect(html).toContain("https://tsc.hk");
      expect(html).toContain("built with crepuscularity + moonshine");
    } finally {
      await server.stop(true);
    }
  });

  test("builds a deployable dist", async () => {
    for (const path of ["404.html", "xterm-LICENSE.txt", "fonts/geist-mono-latin-400-normal.woff2", "v64/libv86.mjs", "v64/v86.wasm", "v64/LICENSE.txt"]) {
      expect(Bun.file(resolve(outDir, path)).size).toBeGreaterThan(0);
    }
  });

  test("Pages bypasses cached guest files and leaves the desktop static", async () => {
    const routes = await Bun.file(resolve(outDir, "_routes.json")).json();
    expect(routes).toEqual({
      version: 1,
      include: ["/console", "/console/*", "/shell.js", "/v86", "/v86/*"],
      exclude: [],
    });
    const { default: worker } = await import(resolve(outDir, "_worker.js"));
    const env = { ASSETS: { fetch: () => new Response("cached asset") } };
    for (const path of ["/console", "/console/", "/console/index.html", "/shell.js", "/v86", "/v86/space-multiboot.bin", "/v86/kernel-build-id.txt?v=old"]) {
      for (const method of ["GET", "HEAD"]) {
        const res = await worker.fetch(new Request(`https://space.tsc.hk${path}`, { method }), env);
        expect(res.status).toBe(404);
        expect(res.headers.get("cache-control")).toBe("no-store");
        expect(await res.text()).toBe("");
      }
    }
    for (const path of ["/", "/desktop.js", "/v64/standard.bin", "/v64/v86.wasm", "/v64/libv86.mjs"]) {
      const res = await worker.fetch(new Request(`https://space.tsc.hk${path}`), env);
      expect(await res.text()).toBe("cached asset");
    }
  });

  test("retired and unknown paths return 404", async () => {
    const server = createBunServer({ fetch: handler, port: 0, staticDir });
    try {
      for (const path of ["/nope", "/console", "/console/", "/console/index.html", "/shell.js", "/v86/space-multiboot.bin"]) {
        const res = await fetch(`${server.url.origin}${path}`);
        expect(res.status).toBe(404);
      }
    } finally {
      await server.stop(true);
    }
  });
});
