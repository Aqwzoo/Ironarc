# Ironarc
# IronArc — 240 Hz Active-Ragdoll Physics Dueler

A high-skill, clean-scoring 2D articulated physics dueler written in **C++20 + Raylib** with zero external dependencies beyond Raylib itself.

## Key Systems

- **240 Hz Hybrid Physics Solver:** PBD/Verlet active-ragdoll skeleton coupled bi-directionally to a rigid-body rotational weapon (`I = mL²/12 + md²`). No canned attack animations — blade speed, momentum, and balance emerge from torque, leverage, and footing.
- **Continuous Swept Capsule CCD:** Exact Ericson segment-vs-segment closest-point tests swept 4× per physics tick to eliminate tunneling on fast swings.
- **Material & Armor Zone Hitboxes:** Separate response curves for **steel cuirass plates** (deflects sloppy, misaligned swings), **visor/gorget/wrist padding gaps** (reward half-sword thrusts), and **thigh hits** (shatter poise).
- **Forte vs. Foible Weapon Binds:** Blade-on-blade contact calculates leverage from the contact point (`guard` > `tip`), stance brace, weapon mass, and half-sword grip.
- **Zero-Dependency JSON Stages (`levels.json`):** 6 escalating trials (raised stone steps, ring-out ledges, swinging counterweight pendulum) loaded by a built-in RFC-8259-subset parser.
- **Speedrun Telemetry & PB Ghost Replays:** Millisecond run timer, `S+`–`C` rank grading, and compact binary ghost silhouettes (`pb_ghost_lvlN.bin`) recorded at 30 Hz.
- **Procedural C++ DSP Audio:** Synthesizes metallic clashes, parry harmonic rings, plate deflections, velocity-scaled swing whooshes, posture-break drops, and victory chords directly into Raylib waves at startup.
- **Live Hitbox Debug Overlay (`H` / `F1`):** Renders exact capsules, material zones, swept blade paths, and contact normals in real time.

## Controls

| Input | Action |
|---|---|
| `A` / `D` | Footwork step left / right |
| `S` | Crouch / low guard |
| `Space` / `W` | Step-dash / lunge (input buffered + coyote time) |
| `Mouse Aim` | Drive dominant hand & blade angle |
| `LMB (Hold)` | Strike / drive angular swing torque |
| `RMB (Hold)` or `Q` | **Half-Sword Grip** (locks off-hand onto blade midpoint for leverage & gap thrusts) |
| `Shift` | Brace / stiff parry stance |
| `H` or `F1` | Toggle Hitbox & Contact Vector Debug Overlay |
| `G` | Toggle PB Ghost Replay |
| `M` | Mute / unmute procedural audio |
| `R` | Instant zero-latency trial restart |
| `Esc` / `P` | Pause / stage menu |

## Build

Requires **CMake 3.16+** and a **C++20** compiler (Raylib 5.5 is auto-fetched if not installed locally):

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
./build/ironarc
