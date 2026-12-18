import { describe, expect, test } from "bun:test";
import { createBunServer } from "@tschk/moonshine-deploy-bun";
import { tryServeStatic } from "@tschk/moonshine-server";
import { resolve } from "node:path";
import { buildSite } from "../src/build";
import { renderDocument, renderResponse } from "../src/document";

const outDir = resolve(import.meta.dir, "..", "dist");
const staticDir = await buildSite(outDir);

async function handler(request: Request): Promise<Response> {
  const url = new URL(request.url);
  const pathname = url.pathname.replace(/\/+$/, "") || "/";

  if (pathname === "/" || pathname === "/console") {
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
      expect(html).toContain('href="/console/"');
      expect(html).not.toContain("/shell.js");
      const desktop = html.match(/src="(\/desktop\.js\?v=[a-f0-9]{16})"/)?.[1];
      expect(desktop).toBeDefined();
      expect(html).toContain('<canvas');
      expect(html).not.toContain('<img');
      expect(html).toMatch(/href="https:\/\/github.com\/softwarecorporation\/space"[^>]*>softwarecorporation\/space<\/a>/);
      for (const id of ["display", "startup", "message", "hint"]) {
        expect(html).toContain(`id="${id}"`);
      }
      const entry = await (await fetch(`${server.url.origin}${desktop}`)).text();
      for (const asset of ["libv86.mjs", "v86.wasm", "standard.bin"]) {
        expect(entry).toContain(`/v64/${asset}`);
      }
      expect(html).toContain("https://tsc.hk");
      expect(html).toContain("built with crepuscularity + moonshine");
    } finally {
      await server.stop(true);
    }
  });

  test("carries every element the shell mounts against", async () => {
    const html = await renderDocument(new Request("http://localhost/console/"));
    expect(html).toBe(await Bun.file(resolve(outDir, "console/index.html")).text());
    expect(html).toContain("loading Space shell");
    expect(html).toContain("<meter");
    expect(html).toContain("/shell.js");
    for (const id of [
      "screen_container",
      "terminal",
      "boot_status",
      "boot_message",
      "boot_progress",
    ]) {
      expect(html).toContain(`id="${id}"`);
    }
  });

  test("serves the bundled shell without bare imports", async () => {
    const server = createBunServer({ fetch: handler, port: 0, staticDir });
    try {
      const res = await fetch(`${server.url.origin}/shell.js`);
      expect(res.status).toBe(200);
      const source = await res.text();
      expect(source).not.toMatch(/^import[\s\S]*?["']ghostty-web["']/m);
    } finally {
      await server.stop(true);
    }
  });

  test("builds a deployable dist", async () => {
    expect(await Bun.file(resolve(outDir, "index.html")).exists()).toBe(true);
    expect(await Bun.file(resolve(outDir, "shell.js")).exists()).toBe(true);
    expect(
      await Bun.file(
        resolve(outDir, "fonts", "geist-mono-latin-400-normal.woff2"),
      ).exists(),
    ).toBe(true);
  });

  test("unknown path returns 404", async () => {
    const server = createBunServer({ fetch: handler, port: 0, staticDir });
    try {
      const res = await fetch(`${server.url.origin}/nope`);
      expect(res.status).toBe(404);
    } finally {
      await server.stop(true);
    }
  });
});
