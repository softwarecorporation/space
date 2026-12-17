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

.site {
  width: min(90%, 78rem);
  margin: auto;
  font: 1.0625rem/1.55 system-ui, sans-serif;
  color: #bcbcc4;
}

.site header, .site footer, .site nav {
  display: flex;
  flex-wrap: wrap;
  align-items: center;
  justify-content: space-between;
  gap: 1rem;
  font: .875rem/1.5 GeistMono, monospace;
}

.site header, .site footer { padding: 2rem 0; }
.site h1, .site h2, .site h3, .site figure, .site p { margin: 0; }
.site h1 { font-size: clamp(3rem, 7vw, 6rem); letter-spacing: -.08em; line-height: 1; }
.site h1, .site h2, .site h3, .site a { color: #fafafa; }
.site a { text-underline-offset: .24em; }
.site a:focus-visible { outline: 2px solid white; outline-offset: 5px; }
.site .intro { max-width: 49em; font-size: clamp(1.2rem, 2vw, 1.55rem); line-height: 1.4; }
.site section { margin-top: 3rem; }
.site h2 { font: 1rem/1.5 GeistMono, monospace; }
.site h3 { font-size: 1.3rem; font-weight: 550; margin: .8rem 0 .12rem; }
.captures, .detail { display: grid; gap: 2rem; }
.captures { grid-template-columns: repeat(2, 1fr); margin-top: 1.2rem; }
.captures a, .captures img { display: block; width: 100%; height: auto; }
.captures img { outline: 1px solid #38383e; }
.detail, .site footer { border-top: 1px solid #38383e; padding-top: 2rem; }
.detail { grid-template-columns: 1fr 2fr; }
.detail div { max-width: 64ch; }
.detail p + * { margin-top: 1rem; display: block; }
.site footer { margin-top: 3rem; }

@media (max-width: 760px) {
  .captures, .detail { grid-template-columns: 1fr; }
  .detail { gap: 1rem; }
  .site nav { width: 100%; font-size: .75rem; gap: .5rem; }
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
