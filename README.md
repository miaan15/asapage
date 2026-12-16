# asapage

> "ah sh** another project about game engine"

A small C game engine on top of raylib, one translation unit, header-only subsystems.

---

## A note on what this is

This project is **not** an initiative, a framework, a rival engine, or a statement about how
things "should" be done. It is simply a collection of ideas from one person's point of view that
turned out to be useful in the right context. Take what fits your problem, ignore the rest.

---

## Quick start

```sh
./config.sh      # one-time run
./build.sh       # compile
./run.sh         # build + run the game
./hotreload.sh   # build + run, loading the newest checkpoint before launch
```

### Build requirements

- GNU `gcc`
- OpenGL 4.3

---
## Systems

**Memory.** One arena owns everything, split into permanent storage plus double-buffered
per-tick and per-frame scratch, and a temporary file region. No heap allocation or individual
frees; scratch is wiped on schedule.

**Handles.** Pooled objects carry an index plus a validation tag so stale keys are detected.
Slot zero is a stub: bad lookups return it and log instead of returning null.

**Strings.** Zero-copy views for literals, fixed ring buffers for temporary built strings,
custom formatters, and fixed-buffer variants for anything that must persist.

**Loop.** Fixed tick simulation, rendered every frame with interpolation between previous and
current states. Gameplay uses tick input; UI, editor, and camera use frame input. Input between
ticks is accumulated and delivered at the next tick, with releases held one extra tick so quick
taps are never lost.

**Graphics.** Flat asset tables with keys and guaranteed defaults (white texture, default shader,
primitive meshes). Models contribute geometry only; sub-meshes are merged into one. Objects blend
tick transforms for rendering. The camera rig has a raw editor mode and an interpolated gameplay
mode. The shader is simple texture tint + ambient + a few directional lights with weak specular.

**Entities.** A logic transform plus an optional bound object, attached child objects, per-entity
data, a small state machine, and optional update callback. Destruction is deferred and cleaned up
in one pass.

**Effects.** Per-entity linked lists of typed effects, backed by bitmasks so "has type X" is
constant time. A game callback resolves live effects each tick.

**Actions.** A per-tick queue of small entity-to-entity messages, resolved by a game callback
with dead targets skipped, then cleared.

**Checkpoints.** Registered memory ranges are saved and loaded as raw bytes, with layout
identifiers so mismatches are skipped safely. Only permanent memory is registered. After a load,
process-local things (asset handles, temporary lists) are re-resolved. Clean exit saves one
automatically for hot reload.

**Editor/UI.** Free-fly editor camera, plus a browser listing checkpoints newest first with load,
delete, and close. Saving works in both modes.