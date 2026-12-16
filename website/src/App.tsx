export const description =
  "Space 0.1.0 — a dynamic nanokernel with SCI v2 GNOME and Alpenglowed desktop shells, Geist TrueType typography, and fifteen preinstalled apps on APP-API v1. Running in the browser via v86.";

export const title = "Space 0.1.0";

export default function App() {
  return (
    <div data-moonshine-root="true">
      <header className="boot-top-bar" aria-label="Space links">
        <a
          href="https://github.com/softwarecorporation/space/releases"
          target="_blank"
          rel="noopener noreferrer"
        >
          softwarecorporation/space
        </a>
        <span className="boot-top-sep" aria-hidden="true">
          ·
        </span>
        <span title="dynamic nanokernel: SCI v2 GNOME + Alpenglowed desktops, 15 dynamic apps, APP-API v1">
          v0.1.0
        </span>
        <span className="boot-top-sep" aria-hidden="true">
          ·
        </span>
        <a href="https://tsc.hk" target="_blank" rel="noopener noreferrer">
          tsc.hk
        </a>
      </header>
      <main id="screen_container" className="page-shell" aria-label="Space OS">
        <div className="hidden" />
        <canvas className="hidden" />
        <pre
          id="terminal"
          className="hidden"
          tabIndex={0}
          aria-label="Space console"
        />
        <section id="boot_status" className="boot-status" aria-live="polite">
          <p id="boot_message">loading Space shell</p>
          <meter id="boot_progress" min={0} max={100} value={0}>
            0%
          </meter>
        </section>
      </main>
      <footer className="site-credit">built with crepuscularity + moonshine</footer>
    </div>
  );
}
