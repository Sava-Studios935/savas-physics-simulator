# Sava's Physics Simulator  —  version 1.0

**An offline physics, electronics and maths lab for your desktop.** Build experiments with rigid bodies, circuits, light rays, orbits, reactors, sound waves and quantum wave packets, then watch them run in real time. Everything is computed from the actual equations, runs entirely on your computer, needs no internet and no account, and is free software (GPLv3). For Windows and Linux. Written in C++17 with Dear ImGui, GLFW and Box2D.

**[⬇ Download the latest version](https://github.com/Sava-Studios935/savas-physics-simulator/releases/latest)**  (Windows installer, Linux .deb and .tar.gz)

Website: [savastudios.com](https://savastudios.com)  ·  Program page: [sps.savastudios.com](https://sps.savastudios.com)

One program, many labs:

| Area | What it does |
|---|---|
| **Home** | Start screen: new simulation, open an `.sps` file, templates (ramp, lever, collision, pendulum, magnets, explosion, gravity), recent files. |
| **Physics Sandbox** | Box2D rigid bodies with exact mass, friction, bounce, drag, charge, applied force; surfaces of any shape; levers, pivots, ropes, rods, springs; torque and moment tables; mutual gravity, buoyancy, wind, electric field; magnets, iron and a uniform magnetic field (dipole forces, torque, Lorentz force), mutual gravity between bodies; liquids (water, honey, milk, oil, …); explosions with energy split; relativistic force law (speed stays below c); multi-select, copy/paste, undo/redo, autosave and crash recovery. |
| **Electronics Lab** | Its own tab: drop parts on the grid, they snap and wire themselves (or drag from a terminal dot). Exact circuit solver (Ohm, Kirchhoff, RC/RL, AC; battery, resistor, bulb, switch, capacitor, inductor, diode, LED, AC source, rheostat, fuse, current source, meters), values shown with SI prefixes (mV, µA, kΩ…), examples, shift-select, copy/paste, undo/redo. |
| **Formula Lab** | About 200 typeset formulas (mechanics, rotation, waves, fluids, electricity, circuits, optics, acoustics, nuclear, space, relativity). Solve for any variable, step-by-step substitution, plot against one input. Physical constants in 6 groups; a **Derivation** view shows how a formula follows from basic laws (78 of ~205 formulas; the rest are laws/definitions). |
| **Math Solver** | Equations, inequalities, systems and plain expressions (`6 + 4`) with steps, verification, number line and graph. |
| **Function Grapher** | `y=f(x)`, parametric, polar, implicit/inequalities, vector fields with streamlines, sliders a–d, automatic roots/extrema/intersections/asymptotes. |
| **Vector Lab** | Draggable vectors, sums, dot/cross products, projections, equilibrant. |
| **Optics Lab** | **Sandbox** (default): place sources, mirrors, lenses and prisms freely, drag/rotate, exact 2D ray tracing with dispersion. Plus the older template modes (refraction, TIR, diffraction/interference). |
| **Space Lab** | Double-precision N-body gravity, orbits, black holes, spacetime-curvature view. Editable: drag bodies, change mass/position/velocity, add/remove, place planets, stars, moons or black holes, circular or elliptical Kepler orbits with e, a, periapsis, apoapsis, period; velocity (red) and gravity-force (blue) vectors; presets incl. the solar system, Jupiter's Galilean moons, Pluto–Charon, Halley's comet and planets around a black hole. |
| **Nuclear Lab** | **Sandbox** (default): paint a reactor from fuel/moderator/absorber cells, 2D Monte Carlo neutron transport with k-effective; build decay chains. Plus atomic masses, binding energy, Q-values, fission/fusion. |
| **Acoustics Lab** | **Sandbox** (default): draw walls, foam and gas regions, place sources and microphones in a 2D wave (FDTD) simulation with an oscilloscope. Plus the older template modes with sound output. |
| **Quantum Lab** | 1D Schrödinger wave packet (split-step FFT) with tunnelling, drawable potentials and measurement; stationary states and superpositions; double slit with single particles; hydrogen orbitals and photon transitions; **2D Sandbox** (128×128 split-step) with drawn walls, wave packets and measurement. |

Languages: English (default), Serbian, Spanish, French, German, Chinese (Simplified). All texts are in `assets/lang/lang.txt` (embedded in the exe); a `lang.txt` next to the exe overrides it.

## Install / run
**Linux:** Debian/Ubuntu/Mint: `sudo apt install ./savas-physics-simulator_1.0_amd64.deb`. Any other distribution: extract `savas-physics-simulator-linux.tar.gz` and run `./install.sh` (no root needed). Both are on the Releases page.

**Windows:** run `SavasPhysicsSimulator-Setup.exe` (per-user install, no admin rights; pick the language, optional desktop shortcut; `.sps` files open with a double-click), or just run `SavasPhysicsSimulator.exe` from the zip.
Windows SmartScreen will warn about an *unknown publisher* because the installer and exe are not code-signed ("More info" → "Run anyway").

The window is borderless (like a game). Windowed mode: Settings. Alt+F4 asks Exit / Save / Don't save / Cancel.

## Build on Linux
Needs a C++17 compiler, CMake 3.16+, and the OpenGL, X11 and ALSA development packages.
```
# Debian / Ubuntu
sudo apt install build-essential cmake libgl1-mesa-dev libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev libasound2-dev

cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
./build/SavasPhysicsSimulator            # or: ./build/SavasPhysicsSimulator project.sps
```
(`-DFIZ_TESTS=OFF` skips the unit tests and builds faster.)

## Build for Windows (cross-compile from Linux)
```
cmake -S . -B build-win -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-w64.cmake -DCMAKE_BUILD_TYPE=Release
cmake --build build-win
makensis installer/installer.nsi        # produces installer/SavasPhysicsSimulator-Setup.exe Dear ImGui and Box2D carry small local patches (see `third_party/box2d/PATCHES.txt` and the hooks in `third_party/imgui/imgui.cpp`).
```
Third-party code is vendored in `third_party/` (Dear ImGui 1.91.9, GLFW 3.4, Box2D 2.4.2). Fonts are embedded.

## Tests
`test_phys` (33), `test_phys2` (54), `test_circuit` (40), `test_quantum` (43), `test_core` (20), `test_formulas` (every formula, every variable), `test_nbody`, `tests/fuzz_vs_sympy.py` (solver vs sympy).

## Honest limitations
* The GUI was tested only under Wine/Xvfb, not on a physical Windows 11 machine. Borderless window behaviour, installer, high-DPI scaling and sound output are unverified on real hardware.
* The installer/exe are unsigned: SmartScreen will warn.
* Translations (Serbian, Spanish, French, German, Chinese) were written by an AI and not reviewed by native speakers. The solver's step-by-step explanations are English only.
* A 2D "ball" is a disk (balls default to solid-sphere inertia, switchable). Static friction is not μ·N; the table shows both.
* Collisions at relativistic speed are Newtonian (only the force law is relativistic); Box2D uses single-precision floats (max speed ≈ 299 792 448 m/s, huge coordinates lose accuracy). Rigid joints lose roughly 0.5 %/s of energy.
* Optics is paraxial; acoustics is a 2D model; black holes use the pseudo-Newtonian Paczyński–Wiita force; the rubber-sheet/Flamm view is an analogy; the chain reaction is a toy model. The "liquid glass" look is an imitation made with ImGui drawing.
* Animation smoothness was judged only from screenshots.
* Quantum Lab is 1D in natural units (ħ = m = 1); the double-slit pattern uses the far-field formula, not a wave simulation; hydrogen orbitals are non-relativistic. Circuit AC is limited by a 1/240 s step; diode/LED are simple exponential models.
* Only about 38 % of formulas have a derivation, and some derivations are heuristic.
* Version 1.0: Settings now has *Display scaling* (automatic or 100–200 %) and *Sharp text* (pixel-aligned glyphs, on by default) for a crisper picture on high-DPI screens; the red "Message from Dear ImGui" hover warning was traced to two widgets sharing one ID (Optics and Quantum example buttons) and fixed; Formula Lab, Nuclear and Acoustics sandboxes were made lighter per frame.
* Settings gained Graphics (MSAA, text sharpness, smooth lines, circle detail) and Simulation (solver precision, fragment limit, fragment collisions, continuous collision) sections. Explosion glitching was reproduced and fixed with a stress test (`tests/test_blast.cpp`, 30/60 bombs in a closed room); whether the "blurry picture" report has the same cause on your machine was not reproduced here — Windows display scaling is the most likely culprit, so check it if it persists.
* One file for everything: the **File** button in the top bar (Save everything Ctrl+S, Open… Ctrl+O, New simulation Ctrl+N, Save as… Ctrl+Shift+S, recent files) stores the Physics Sandbox and every lab (Optics, Acoustics, Nuclear, Quantum, Space, Grapher, Vectors, Formulas, Solver) in one `.sps` project file (header `SPS-PROJECT`; older single-scene and `SPS-LAB` files still open): objects, walls, materials, the running simulation (acoustic field, reactor statistics, decay progress, wave function, planet trails), views and selected tools.
* Every lab has a guided tour (book button in the top bar; it opens by itself on the first visit). In labs with a pan/zoom canvas, hover and use W A S D / arrows to move and Q E / − + to zoom; the Nuclear and Quantum grids and the Acoustics sandbox are fixed views. Not stored: the animation of the small particle toys in the Nuclear template modes. Optics: 2D ideal thin lenses, no wave effects. Acoustics: 2D FDTD, poorly resolved above ~1200 Hz, slow motion. Nuclear: two neutron groups with effective cross sections; no temperature feedback, delayed neutrons or time evolution. Quantum 2D: 128×128 grid, natural units.

## Edit menu and shortcuts
The **Edit** menu next to File (Undo, Redo, Cut, Copy, Paste, Delete, Select all) and the keyboard shortcuts (Ctrl+Z / Y / X / C / V / A, Del) work in the Sandbox, Optics, Space, Acoustics and Electronics (including Shift+click and rubber-band multi-select). Vectors, Nuclear (reactor grid) and Quantum (2D sandbox) have undo/redo only.

## License
GNU General Public License v3.0 or later - see [LICENSE](LICENSE). Not for sale; copy, study, modify and redistribute it freely under the same license.

Third-party code bundled in `third_party/` keeps its own, GPLv3-compatible license: GLFW (`third_party/glfw/LICENSE.md`, zlib/libpng), Dear ImGui (`third_party/imgui/LICENSE.txt`, MIT), Box2D (`third_party/box2d/LICENSE`, MIT).
