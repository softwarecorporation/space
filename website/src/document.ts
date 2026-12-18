import { reactRenderer } from "@tschk/moonshine-react";
import type { RenderContext, RouteArtifact } from "@tschk/moonshine-framework";
import { resolve } from "node:path";
import { globalCss } from "./styles";

// Pages caches both the client and the packed guest for four hours. Give
// them one cache key so returning browsers pick up protocol changes together.
const desktopHash = new Bun.CryptoHasher("sha256");
desktopHash.update(await Bun.file(resolve(import.meta.dir, "desktop.js")).arrayBuffer());
const image = Bun.file(resolve(import.meta.dir, "../public/v64/standard.bin"));
if (await image.exists()) desktopHash.update(await image.arrayBuffer());
const desktopVersion = desktopHash.digest("hex").slice(0, 16);

const home: RouteArtifact = {
  id: "home",
  path: "/",
  file: resolve(import.meta.dir, "App.tsx"),
  mode: "static",
  runtime: "bun",
  decision: "server",
  clientEntries: [`/desktop.js?v=${desktopVersion}`],
};

const guest: RouteArtifact = {
  ...home,
  id: "console",
  path: "/console/",
  file: resolve(import.meta.dir, "Console.tsx"),
  clientEntries: ["/shell.js"],
};

const headTags = [
  '<meta charset="utf-8">',
  '<meta name="viewport" content="width=device-width, initial-scale=1">',
  '<link rel="preload" href="/fonts/geist-mono-latin-400-normal.woff2" as="font" type="font/woff2" crossorigin>',
  `<style>${globalCss}</style>`,
].join("");

export async function renderDocument(request: Request): Promise<string> {
  const isGuest = new URL(request.url).pathname.replace(/\/+$/, "") === "/console";
  const title = isGuest ? "Space | 32-bit shell" : "Space 0.1.0";
  const description = isGuest
    ? "Run a separate 32-bit Space kernel in v86 with a serial shell and temporary files."
    : "Run Space’s Orbit and Alpenglowed desktops, 13 windowed apps and SpaciousFS in your browser.";
  const context: RenderContext = {
    request,
    route: isGuest ? guest : home,
    params: {},
    data: null,
    signal: request.signal,
  };
  const html = await reactRenderer.prerender(context);
  return html
    .replace("<html>", '<html lang="en">')
    .replace("<head>", `<head>${headTags}<title>${title}</title><meta name="description" content="${description}">`)
    .replace("</body>", `<script type="module" src="${context.route.clientEntries[0]}"></script></body>`);
}

export async function renderResponse(request: Request): Promise<Response> {
  return new Response(await renderDocument(request), {
    headers: { "content-type": "text/html; charset=utf-8" },
  });
}
