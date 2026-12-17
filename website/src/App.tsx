const repository = "https://github.com/softwarecorporation/space";

const captures = [
  ["orbit", "Orbit", "Arrange windows freely across four workspaces."],
  ["alpenglowed", "Alpenglowed", "Tile windows in two columns or switch to floating windows."],
  ["overview", "Orbit Overview", "Press Tab to find apps and files or switch to an open window."],
  ["command-bar", "Alpenglowed command bar", "Search files with /query, calculate an expression or run a command with >."],
];

export default function App() {
  return (
    <div data-moonshine-root="true" className="site">
      <header>
        <h1>Space</h1>
        <nav>
          <a href={repository}>Source</a>
          <a href={`${repository}/releases`}>Releases</a>
          <a href="/console/">Try the 32-bit shell</a>
        </nav>
      </header>
      <main>
        <p className="intro">Space is a component-based operating system. Switch between Orbit and Alpenglowed in Settings → Desktop Shell without closing your windows.</p>
        <section aria-labelledby="desktops">
          <h2 id="desktops">x86_64 desktops in QEMU</h2>
          <div className="captures">
            {captures.map(([file, name, caption]) => (
              <figure key={file}>
                <a href={`/desktops/${file}.png`}>
                  <img src={`/desktops/${file}.png`} width="1920" height="1080" alt={`${name} at full resolution`} />
                </a>
                <figcaption><h3>{name}</h3>{caption}</figcaption>
              </figure>
            ))}
          </div>
        </section>
        <section className="detail">
          <h2>13 windowed apps</h2>
          <div>
            <p>Open a document in Files to read it in Reader, inspect bytes in Hex Inspector or edit text under 16 KiB in Text Editor. Press Ctrl+S to save.</p>
            <p>Both desktops also include Terminal, Calculator, Base Converter, Tasks, Calendar, Clocks, System Monitor, Component Graph and Settings.</p>
            <p>The standard image ships 15 loadable components for <code>runapp</code>. The desktop itself counts as one.</p>
          </div>
        </section>
        <section className="detail">
          <h2>SpaciousFS</h2>
          <div>
            <p>Space stores files and directories on a RAM disk or an NVMe volume. The editor saves documents there, and Tasks keeps its checklist in <code>/tasks.txt</code>.</p>
            <p>With all writers stopped, a <a href={`${repository}/blob/main/docs/spaciousfs.md`}>host tool</a> can compress and encrypt a full disk image. Live volumes have no encryption, transparent compression or online snapshots.</p>
          </div>
        </section>
        <section className="detail">
          <h2>Browser shell</h2>
          <div>
            <p>v86 boots a separate 32-bit kernel with a serial console. Try <code>help</code> or <code>ls</code>. Files live in memory until you reload or leave. This guest has no graphical desktop or SpaciousFS volume.</p>
            <a href="/console/">Open the 32-bit shell</a>
          </div>
        </section>
      </main>
      <footer><span>built with crepuscularity + moonshine</span><a href="https://tsc.hk">tsc.hk</a></footer>
    </div>
  );
}
