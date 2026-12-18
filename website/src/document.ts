import { reactRenderer } from "@tschk/moonshine-react";
import type { RenderContext, RouteArtifact } from "@tschk/moonshine-framework";
import { resolve } from "node:path";
import { globalCss } from "./styles";

// Pages caches both the client and the packed guest for four hours. Give
// them one cache key so returning browsers pick up protocol changes together.
const desktopHash = new Bun.CryptoHasher("sha256");
for (const file of ["desktop.js", "guest-shell.js", "../bun.lock"]) {
  desktopHash.update(await Bun.file(resolve(import.meta.dir, file)).arrayBuffer());
}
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

const headTags = [
  '<meta charset="utf-8">',
  '<meta name="viewport" content="width=device-width, initial-scale=1">',
  '<link rel="preload" href="/fonts/geist-mono-latin-400-normal.woff2" as="font" type="font/woff2" crossorigin>',
  `<style>${await Bun.file(require.resolve("@xterm/xterm/css/xterm.css")).text()}\n${globalCss}</style>`,
].join("");

export async function renderDocument(request: Request): Promise<string> {
  const title = "Space 0.1.0";
  const description = "Run Space’s Orbit and Alpenglowed desktops, 13 windowed apps and SpaciousFS in your browser.";
  const context: RenderContext = {
    request,
    route: home,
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
