export default function App() {
  return (
    <main data-moonshine-root="true" className="desktop">
      <header>
        <a href="https://github.com/softwarecorporation/space" target="_blank" rel="noopener noreferrer">softwarecorporation/space</a>
        <span>v0.1.0</span>
        <a href="https://tsc.hk" target="_blank" rel="noopener noreferrer">tsc.hk</a>
      </header>
      <section>
        <div id="display" hidden>
          <div />
          <canvas tabIndex={0} aria-label="Space desktop. Tab opens apps. F8 releases the keyboard." />
        </div>
        <div id="startup" role="status">
          <span id="message">Loading Space…</span>{" "}
          <button hidden>Restart</button>
        </div>
      </section>
      <footer>
        <span id="hint">Files last until you reload</span>
        <a href="/console/" target="_blank" rel="noopener noreferrer">32-bit shell</a>
        <span>built with crepuscularity + moonshine</span>
      </footer>
    </main>
  );
}
