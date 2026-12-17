export default function Console() {
  return (
    <div data-moonshine-root="true">
      <header className="boot-top-bar">
        <a href="/">← Space</a>
        <span>v86 · i386 · temporary files</span>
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
    </div>
  );
}
