export const globalCss = `@font-face {
  font-family: GeistMono;
  font-style: normal;
  font-weight: 400;
  font-display: swap;
  src: url("/fonts/geist-mono-latin-400-normal.woff2") format("woff2");
}

:root {
  color-scheme: dark;
  font-family: GeistMono, SFMono-Regular, Menlo, Monaco, Consolas, Liberation Mono, Courier New, monospace;
}

html,
body {
  margin: 0;
  background: #000;
  color: #fff;
  -webkit-font-smoothing: antialiased;
}

.desktop {
  display: grid;
  grid-template-rows: auto minmax(0, 1fr) auto;
  height: 100dvh;
  font-size: clamp(11px, 1vw, 14px);
  color: #a1a1aa;
}

.desktop header, .desktop footer {
  display: flex;
  flex-wrap: wrap;
  align-items: center;
  gap: .4em 1.2em;
  padding: .8em 1.2em;
}

.desktop header { justify-content: flex-end; }
.desktop a { color: #fafafa; text-underline-offset: .22em; }
.desktop footer span:last-child { margin-left: auto; }
.desktop section { display: grid; place-items: center; container-type: size; }
#serial { max-width: 100cqw; max-height: 100cqh; overflow: auto; }
#switch-view { font: inherit; background: none; color: #fafafa; border: 0; padding: .3em 0; text-decoration: underline; text-underline-offset: .22em; cursor: pointer; }
#switch-view:disabled { color: #a1a1aa; text-decoration: none; cursor: default; }
#display { position: relative; width: min(100cqw, 177.7778cqh); aspect-ratio: 16/9; }
#display canvas {
  width: 100% !important;
  height: 100% !important;
  touch-action: pinch-zoom;
  cursor: default;
  outline-offset: -1px;
}
#display canvas[aria-hidden] { position: absolute; inset: 0; pointer-events: none; }
#display canvas:focus-visible, #display canvas:focus-visible + canvas { outline: 1px solid #74747b; }
#startup button { font: inherit; margin-left: .6em; padding: .5em 1em; }

@media (max-width: 850px), (max-height: 500px) {
  .desktop footer span:last-child { display: none; }
  .desktop header, .desktop footer { padding: .5em .8em; justify-content: center; }
}
`;
