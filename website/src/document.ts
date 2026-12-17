import { reactRenderer } from "@tschk/moonshine-react";
import type { RenderContext, RouteArtifact } from "@tschk/moonshine-framework";
import { resolve } from "node:path";
import { globalCss } from "./styles";

const clientEntry = "/shell.js";

const home: RouteArtifact = {
  id: "home",
  path: "/",
  file: resolve(import.meta.dir, "App.tsx"),
  mode: "static",
  runtime: "bun",
  decision: "server",
  clientEntries: [],
};

const guest: RouteArtifact = {
  ...home,
  id: "console",
  path: "/console/",
  file: resolve(import.meta.dir, "Console.tsx"),
  clientEntries: [clientEntry],
};

const headTags = [
  '<meta charset="utf-8">',
  '<meta name="viewport" content="width=device-width, initial-scale=1">',
  '<link rel="preload" href="/fonts/geist-mono-latin-400-normal.woff2" as="font" type="font/woff2" crossorigin>',
  `<style>${globalCss}</style>`,
].join("");

const bodyTags = `<script type="module" src="${clientEntry}"></script>`;

export async function renderDocument(request: Request): Promise<string> {
  const isGuest = new URL(request.url).pathname.replace(/\/+$/, "") === "/console";
  const title = isGuest ? "Space | 32-bit shell" : "Space 0.1.0";
  const description = isGuest
    ? "Run a separate 32-bit Space kernel in v86 with a serial shell and temporary files."
    : "Explore Space’s Orbit and Alpenglowed desktops, 13 windowed apps and SpaciousFS on x86_64.";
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
    .replace("</body>", `${isGuest ? bodyTags : ""}</body>`);
}

export async function renderResponse(request: Request): Promise<Response> {
  return new Response(await renderDocument(request), {
    headers: { "content-type": "text/html; charset=utf-8" },
  });
}
