# Cellular Automata Playground

A 2D cellular automata simulator built in C++ with SFML. Explore 32 preset rules — from Conway's Game of Life to fractal replicators — or invent your own by switching birth and survival numbers on and off while the world is running. Cells are coloured by age, the world can be as fine as one point per cell, and you can draw straight onto it.

<p align="center">
  <img src="assets/screenshot.png" alt="The app: rule list and settings on the left, the Day & Night rule running on the right" width="880">
</p>

<p align="center">
  <img src="assets/demo-maze.gif" alt="Mazectric rule — labyrinthine corridors filling the screen" width="640">
</p>

<p align="center">
  <img src="assets/demo-replicator.gif" alt="Replicator rule — fractal growing from a single seed" width="420">
  &nbsp;&nbsp;
  <img src="assets/demo-organic.gif" alt="Day & Night rule — organic structures with age coloring" width="420">
</p>

Inspired by Stephen Wolfram's *A New Kind of Science* and the idea that extraordinarily complex behavior can emerge from extremely simple rules.

## Run it

**macOS / Linux** — one command builds it (the first time) and starts it:

```bash
./run.sh
```

On first run this installs [SFML 2](https://www.sfml-dev.org/) if it is missing (through Homebrew on macOS; apt, dnf or pacman on Linux). After that it only recompiles when the source changes.

**Windows** — with MinGW-w64 `g++` and SFML 2.6 installed:

```bat
run.bat
```

**No compiler?** Prebuilt downloads for macOS (`.dmg`) and Windows (`.zip`) are on the [Releases page](https://github.com/alexfacehead/cellular-automata/releases). The macOS app is not notarized, so the first time you open it, right-click it and choose **Open**.

### Other ways to build

| Command | What it does |
|---------|--------------|
| `make` | Build `./cellular_automata` |
| `make run` | Build, then run |
| `make app` | macOS: build a double-clickable `CellularAutomata.app` and a `.dmg` |
| `make clean` | Remove the built program |

Or by hand — any C++17 compiler and SFML 2.5 or newer (2.x, not 3):

```bash
# macOS (Homebrew)
c++ -std=c++17 -O2 src/*.cpp -o cellular_automata \
    -I"$(brew --prefix sfml@2)/include" -L"$(brew --prefix sfml@2)/lib" \
    -lsfml-graphics -lsfml-window -lsfml-system -lobjc

# Linux
g++ -std=c++17 -O2 src/*.cpp -o cellular_automata \
    -lsfml-graphics -lsfml-window -lsfml-system
```

The program finds its `resources` folder next to itself, so it can be started from any directory.

## Using it

Everything is in one window:

- **Rule list** (left) — click a rule, or press ↑ / ↓ to walk through them. Each one starts with a pattern that suits it.
- **Born / Survives** — the current rule, as switches. Flip any number and the running world follows the new rule immediately. Press **+** next to the rule's name to keep it under *My Rules*.
- **World settings** — the starting pattern, how dense it is, the cell size, whether the edges wrap around, and the colours.
- **The world** (right) — drag to draw cells; drag starting on a live cell, or right-drag, to erase.
- **Playback bar** — play/pause, single step, restart, clear, speed, and counters for the generation and population.

Hover over any control for a hint, and press **?** for the list of shortcuts.

### Shortcuts

| Key | Action |
|-----|--------|
| Space | Play or pause |
| → | Step one generation |
| R | Restart with a fresh starting pattern |
| C | Clear the world |
| ↑ / ↓ | Previous / next rule |
| + / − | Faster / slower |
| [ / ] | Smaller / larger cells |
| S | Save the current rule and settings to *My Rules* |
| Tab | Hide or show the controls |
| F | Full screen |
| ? | Show the shortcuts |

Your saved rules, your settings and the window size are remembered between runs.

## What Are Cellular Automata?

A cellular automaton is a grid of cells, each either alive or dead. Every step, each cell's next state is determined by a fixed rule applied to its neighborhood (the 8 surrounding cells in 2D). Despite the simplicity of the rules, the resulting behavior can range from static patterns to chaotic turbulence to self-replicating fractals — and the only way to find out what a given rule does is to run it. Wolfram calls this *computational irreducibility*.

This project uses **outer totalistic** rules in **B/S notation**:
- **B** (Birth): the neighbor counts that cause a dead cell to become alive
- **S** (Survival): the neighbor counts that let a living cell stay alive

For example, Conway's Game of Life is **B3/S23** — a dead cell is born with exactly 3 neighbors, and a living cell survives with 2 or 3.

## Features

### 32 Preset Rules (7 Categories)

| Category | Rules |
|----------|-------|
| **Classic** | Conway's Game of Life, HighLife, Life 34, Pseudo Life, Inverse Life |
| **Chaotic** | Seeds, Serviettes, Live Free or Die, Long Life, Gnarl |
| **Fractal** | Replicator, Fredkin |
| **Growth** | Life without Death, Coral, Land Rush, Bugs, Bacteria |
| **Organic** | Diamoeba, Amoeba, Holstein, Vote |
| **Structured** | Day & Night, Anneal, Maze, Mazectric, Gems, Stains, Walled Cities |
| **Other** | Morley (Move), 2x2, Coagulations, Assimilation |

### Custom Rules

Eighteen switches — nine birth conditions and nine survival conditions — cover every outer totalistic 2D rule: 2^18 = 262,144 of them. If your combination happens to be a known rule, its name appears.

### Starting Patterns

- **Auto** (default) — whatever shows the selected rule at its best: a single cell for Replicator, a sparse scattering for Maze, a dense soup for Day & Night, and so on
- **Random** — a random soup at the density you choose, from 1% to 100%
- **Seed** — one cell in the centre (best for symmetric rules like Replicator and Fredkin)
- **Cluster** — a small random 7×7 clump in the centre

### World Size

The world always fills the window. Cell size sets how fine it is: at the default window size, 5-point cells give roughly 190 × 160 cells and 1-point cells about 970 × 800 (over 750,000 cells). Make the window bigger, or go full screen, and the world grows with it. Smaller cells reveal large-scale emergent structures — this is how Wolfram's visualizations in *A New Kind of Science* are presented.

**Edges** can be *Solid* (the world ends at its border) or *Wrap* (what leaves one side comes back on the other).

### Age-Based Coloring

Cells change color the longer they stay alive. In the default *Aurora* palette:

- **White** — just born
- **Cyan** — young
- **Blue** — established
- **Violet** — old, fading to a deep purple

Active frontiers glow white while stable structures settle into blue and purple. Four other palettes (Ember, Moss, Candy, Mono) are one click away.

## Things to Try

- **Replicator** at cell size 1 — watch a fractal grow from a single cell, hit the edges, dissolve into apparent chaos, then re-stabilize into new structures
- **Vote** at cell size 2 — majority-rules smoothing creates organic blobs with deep interiors and bright borders
- **Day & Night** at cell size 1 — a symmetric rule where alive and dead are interchangeable, producing massive shifting structures
- **Mazectric** at cell size 2 — labyrinthine corridors grow from a sparse scattering
- Start **Conway's Game of Life**, then switch on **Born 6** while it runs: you are now in HighLife
- Press **C**, draw something, and step through it one generation at a time with **→**

## Project Structure

```
cellular-automata/
    run.sh / run.bat          Build if needed, then run
    Makefile                  make, make run, make app
    build_release.sh          Builds the macOS .app bundle and .dmg
    src/
        main.cpp              Entry point
        App.h / App.cpp       The window: layout, input, drawing
        Ui.h / Ui.cpp         Small toolkit for buttons, sliders, text
        Grid.h / Grid.cpp     The world and the simulation step
        Rules.h / Rules.cpp   B/S rules and the 32 presets
        Palette.h / .cpp      Age-to-color palettes
        Storage.h / .cpp      Saved rules and remembered settings
        Platform.h / .cpp     File locations and high-resolution displays
    resources/
        arial.ttf             Font used for the interface
        icon.png              App icon
```

Saved rules and settings are stored per user: `~/Library/Application Support/Cellular Automata` on macOS, `%APPDATA%\Cellular Automata` on Windows and `~/.config/cellular-automata` on Linux.

## Acknowledgments

Inspired by the work of Stephen Wolfram, particularly *A New Kind of Science* (2002) and the Wolfram Physics Project. The central insight — that simple deterministic rules can produce behavior that is computationally irreducible, meaning it cannot be predicted without actually running the computation — is what makes cellular automata endlessly fascinating.

## License

MIT License. See [LICENSE](LICENSE) for details.
