import { cp, mkdir, rm, writeFile } from "node:fs/promises";
import { resolve } from "node:path";
import { renderDocument } from "./document";

const root = resolve(import.meta.dir, "..");
const publicDir = resolve(root, "public");
const distDir = resolve(root, "dist");

export async function buildSite(outDir: string = distDir): Promise<string> {
  await rm(outDir, { recursive: true, force: true });
  await mkdir(outDir, { recursive: true });
  for (const dir of ["fonts", "v64"]) {
    await cp(resolve(publicDir, dir), resolve(outDir, dir), { recursive: true });
  }
  await cp(require.resolve("@xterm/xterm/LICENSE"), resolve(outDir, "xterm-LICENSE.txt"));
  for (const file of ["_worker.js", "_routes.json"]) {
    await cp(resolve(import.meta.dir, file), resolve(outDir, file));
  }

  const bundle = await Bun.build({
    entrypoints: [resolve(import.meta.dir, "desktop.js")],
    external: ["/v64/libv86.mjs"],
    outdir: outDir,
    target: "browser",
    format: "esm",
    minify: true,
    naming: "[name].[ext]",
  });
  if (!bundle.success) {
    throw new AggregateError(bundle.logs, "browser bundle failed");
  }

  const html = await renderDocument(new Request("http://localhost/"));
  await writeFile(resolve(outDir, "index.html"), html, "utf8");
  // Without a top-level 404, Cloudflare Pages serves the desktop for every path.
  await writeFile(resolve(outDir, "404.html"), '<title>Not Found</title><a href="/">Return to Space</a>');
  return outDir;
}

if (import.meta.main) {
  const outDir = await buildSite();
  console.log(`space site built → ${outDir}`);
}
