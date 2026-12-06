# bindings.cpp

**Owner: Ammar**

## What it does

It is the bridge between the C++ engine and the web page. Emscripten compiles the engine to WebAssembly, and this file says which functions JavaScript may call and how C++ data becomes JavaScript data. No algorithm lives here; it only wraps `Matcher`.

## Walkthrough

- `class Engine` holds one `Matcher` and has one small method per thing the page needs: `addSong`, `pushFrame`, `pushNote`, `endInput`, `reset`, `setTolerance`, `notes`, `outcome`, `rankingSnapshot`, `stats`, `songContour`.
- `EMSCRIPTEN_BINDINGS(hum_to_search)` at the bottom lists those methods by name. Those names, and every `set("...")` key, are a promise to the front end; the TypeScript side of the same list is `src/engine/types.ts`. Rename one without the other and the page breaks.
- `val` is "any JavaScript value". `val::object()` is `{}`, `val::array()` is `[]`.
- `toVector` turns a JavaScript array of numbers into `vector<float>` (the microphone samples).
- `toFloat32Array` / `toInt32Array` / `toUint8Array` copy a C++ vector into a new JavaScript typed array. The copy (`new_`) matters: WebAssembly memory can move when it grows, so JavaScript must never keep a pointer into it.
- `visitsToJs` sends the trie trace as six flat arrays (node, parent, step, depth, best, state) instead of thousands of small objects. That is much faster to hand over, and the page redraws after every note.
- `outcome` packs the `SearchResult`: query text, budget, top 5, confidence, trie stats, tree stats and the trace.
- `rankingSnapshot` sends the red-black tree as a flat list with child positions, plus height and black height (from `validate()`), so the page can draw it.

## Build

`npm run build:engine` runs one `em++` command (flags in `scripts/build-engine.mjs`). There is no CMake file because one command is enough. The output goes to the web app.

## Complexity

Each call is the cost of the `Matcher` call it wraps, plus O(size of the data) to copy it across. `outcome` copies at most 6,000 trie visits (`MAX_RECORDED_VISITS`).

## Questions to expect

1. **Why C++ for the engine and TypeScript for the page?** The assignment wants C++. Only the browser can open the microphone (Web Audio) and draw, so capture and drawing are TypeScript; every data structure and algorithm runs in C++ through this file.
2. **Why copy arrays instead of sharing memory?** WebAssembly memory can be reallocated when it grows; a view into it would then point at the wrong place.
3. **Why flat arrays for the trace?** Creating thousands of JavaScript objects is slow; six typed arrays are one copy each.
4. **What breaks if you rename `outcome`?** The page calls `engine.outcome()`, so it would fail at runtime. `types.ts` must change with it.
5. **Is this file tested by `build.bat test`?** No. It needs Emscripten. The native tests cover `Matcher`, which is everything this file calls. `npm test` covers the page side.

## Change this live

Add `out.set("songCount", matcher.getLibrary().count());` to `outcome()`, rebuild with `npm run build:engine`, and in the browser console the new field appears on every result. Nothing else breaks, because adding a key is backwards compatible. Removing one (for example `confidence`) would break the confidence meter on the page.
