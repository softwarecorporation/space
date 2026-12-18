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

.boot-top-bar {
  position: fixed;
  top: clamp(14px, 2.4vw, 30px);
  right: clamp(14px, 2.4vw, 30px);
  z-index: 11;
  display: flex;
  flex-wrap: wrap;
  align-items: center;
  justify-content: flex-end;
  gap: 0.35rem 0.5rem;
  font-family: GeistMono, SFMono-Regular, Menlo, Monaco, Consolas, Liberation Mono, Courier New, monospace;
  font-size: clamp(0.75rem, 1.6vw, 0.9rem);
  color: #a1a1aa;
  pointer-events: auto;
}

.boot-top-bar a {
  color: #fafafa;
  text-decoration: underline;
  text-underline-offset: 3px;
}

.boot-top-bar a:hover {
  color: #fff;
}

.page-shell {
  position: fixed;
  inset: 0;
  width: 100%;
  height: 100%;
  overflow: hidden;
  background: #000;
  color: #fff;
}

.hidden {
  display: none;
}

.boot-status {
  pointer-events: none;
  position: fixed;
  bottom: clamp(14px, 2.4vw, 30px);
  left: clamp(14px, 2.4vw, 30px);
  right: clamp(14px, 2.4vw, 30px);
  z-index: 10;
  display: grid;
  gap: 0.625rem;
  max-width: 32.5rem;
  font-family: GeistMono, SFMono-Regular, Menlo, Monaco, Consolas, Liberation Mono, Courier New, monospace;
  font-size: 0.75rem;
  line-height: 1.375;
}

.boot-status p {
  margin: 0;
  color: #fff;
}

.boot-status meter {
  height: 0.75rem;
  width: 100%;
  accent-color: #fff;
}

#boot_status[hidden] {
  display: none !important;
}

#xterm_host {
  position: fixed;
  inset: 0;
  box-sizing: border-box;
  display: flex;
  flex-direction: column;
  min-height: 100dvh;
  min-width: 100vw;
  padding: clamp(28px, 5vw, 64px);
  background: #000;
}

#xterm_host canvas {
  display: block;
  width: 100% !important;
  height: 100% !important;
}

@media (max-width: 640px) {
  #xterm_host {
    padding: 48px 12px 24px 12px;
  }
}

/* ghostty/xterm hidden input caret at (0,0) */
#xterm_host textarea {
  position: fixed !important;
  left: -10000px !important;
  top: 0 !important;
  width: 1px !important;
  height: 1px !important;
  opacity: 0 !important;
  caret-color: transparent !important;
  overflow: hidden !important;
  z-index: -1 !important;
}
`;
