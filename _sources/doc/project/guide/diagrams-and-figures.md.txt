# Design guidelines for ARDORA diagrams and figures

A good technical figure does work that prose alone cannot: it lets a reader see
geometry, timing, causality, or a quantitative trade-off in a single glance. A
poor figure repeats a sentence in boxes, hides its units, or clashes with the
rest of the book.

This guide defines the **ten types of figures and diagrams** used across the
ARDORA documentation—the book chapters, tutorials, showcases, developer notes,
and contributor records—and sets the visual, structural, and technical
guidelines for each one.

Use this guide whenever you create a new visual asset, regenerate a plot,
record a simulation replay, or review a figure in a pull request.

---

## Core communication principles

Before choosing colors or drawing boxes, make sure the figure earns its place
on the page.

1. **Answer one specific question.** Every figure should support a concrete
   observation, comparison, or decision in the surrounding section. If a figure
   tries to show topology, packet framing, and latency results all at once,
   split it into two focused figures.
2. **Lead with a takeaway title and reading cue in the `.rst` caption.** Put
   the informative takeaway as a bold lead-in sentence in the `.. figure::`
   caption (*"**Why a shallow thermocline bends sound away from the buoy.**
   ..."*), followed by a concise reading cue telling the reader what to compare
   or where to start. Keep book SVGs frameless and free of duplicated top
   titles so headings render in the active book theme font, stay searchable,
   support `:ned:` and `:math:` roles, and reflow cleanly on mobile screens.
   Keep `<title>` and `<desc>` inside the SVG for accessibility.
3. **Design for a three-second scan, then deeper inspection.** Establish a clear
   visual hierarchy directly on the page: focal geometry/data → clean inner
   panel grouping (when comparing multiple panels or lanes) → primary
   annotations → supporting metadata. Leave generous whitespace; a figure should
   feel calm, not boxed in.
4. **Label directly; minimize legend hunting.** Put names, quantities, and
   units directly beside curves, paths, and bars whenever space allows. Keep
   legends close to the data they explain, never isolated in a distant corner.
5. **Dual-encode every distinction.** Never rely on hue alone to carry meaning.
   Pair color with stroke style (solid, dashed, dotted), marker shape (circle,
   diamond, triangle, cross), hatching, position, or direct text so figures
   remain clear in grayscale print and for readers with color-vision
   deficiencies.
6. **Be explicit about scale, units, and evidence.** State physical units and
   reference quantities (for example `dB re 1 µPa`, `dB re 1 µPa²/Hz`,
   `s`, `m`), coordinate conventions, whether spatial or temporal spacing is
   to scale or schematic, and whether plotted numbers come from an analytical
   formula, a single run, or a multi-seed campaign. See
   [scientific modelling](../rule/scientific-modelling.md) for evidence tiers.
7. **Keep every figure reproducible and editable.** Vector diagrams must be
   self-contained SVGs with live `<text>` (never outlined glyph paths). Data
   plots must trace to a committed script and configuration; complex hand-tuned
   SVGs and editorial art should keep a sibling `*.prompt.txt` or generator
   script alongside the asset.

---

## Taxonomy of ARDORA figures and diagrams

ARDORA documentation uses **ten distinct visual types** grouped into three
families. Choose the type that best fits the reader’s question before starting
production.

| # | Family | Figure or diagram type | Primary job | Canonical format | ARDORA exemplar |
|---|---|---|---|---|---|
| 1 | Conceptual & System | **Maritime scene & scenario topology** | Orient nodes across sky, sea surface, water column, seabed, and shore | Self-contained SVG | [sea.svg](../../../showcases/maritime/sea.svg), [acoustic-optical-scenario.svg](../../src/users-guide/maritime/acoustic-optical-scenario.svg) |
| 2 | Conceptual & System | **Physics, propagation & geometry schematic** | Explain rays, Fresnel zones, beam cones, sound-speed profiles, ranging geometry, and motion vectors | Self-contained SVG | [fresnel.svg](../../src/users-guide/maritime/fresnel.svg), [paths.svg](../../../showcases/wireless/maritimepropagation/doc/figures/paths.svg) |
| 3 | Conceptual & System | **Protocol exchange, timing & slot diagram** | Show message ordering, propagation vs. transmission overlap, TDMA frames, handshakes, and deadlines | Self-contained SVG | [gateway-sequence.svg](../design/gateway-sequence.svg), [ais-tdma-slots.svg](../../src/users-guide/maritime/ais-tdma-slots.svg) |
| 4 | Conceptual & System | **Architecture, stack & pipeline diagram** | Map protocol layers, module ownership, queues, callbacks, and C++/NED data flows | Self-contained SVG | [maritime-stack-layers.svg](../../src/users-guide/maritime/maritime-stack-layers.svg), [underwater-phy-pipeline.svg](../../src/developers-guide/maritime/underwater-phy-pipeline.svg) |
| 5 | Conceptual & System | **Decision map, roadmap & workflow** | Guide model choice, reading order, debugging funnels, and engineering/research procedures | Self-contained SVG | [learning-path.svg](../../src/learning-path.svg), [acoustic-model-selection.svg](../../src/users-guide/maritime/acoustic-model-selection.svg) |
| 6 | Quantitative Evidence | **Analytical & simulation data plot** | Present curves, latencies, time series, ECDFs, error bars, spatial tracks, and field comparisons | Script-generated SVG (Matplotlib) | [acoustic-physics-curves.svg](../../src/users-guide/maritime/acoustic-physics-curves.svg), [request-latency.svg](../../../showcases/vdes/terrestrial/doc/request-latency.svg) |
| 7 | Quantitative Evidence | **Interactive explanatory instrument** | Let readers vary parameters live, inspect thresholds, and export `omnetpp.ini` snippets | Semantic HTML + inline SVG + JS | [acoustic.html](../../src/instruments/acoustic.html), [arrival-times.html](../../src/users-guide/maritime/arrival-times.html) |
| 8 | Captures, Motion & Editorial | **Simulator capture (Qtenv 2D & OSG 3D)** | Show authentic runtime setups, overlays, and paired visual states directly from OMNeT++ | WebP or PNG (+ `-dark` sibling) | [qtenv.webp](../../../showcases/vdes/terrestrial/doc/qtenv.webp), [qtenv-underwateroptical.png](../../src/users-guide/maritime/qtenv-underwateroptical.png) |
| 9 | Captures, Motion & Editorial | **Animation, packet replay & A/B video** | Reveal dynamic propagation, contention, satellite passes, handover, and synchronized control runs | H.264 MP4 (or offline HTML replay) | [terrestrial-packets.mp4](../../../showcases/vdes/terrestrial/doc/terrestrial-packets.mp4), [demo.html](../../../showcases/maritime/demo.html) |
| 10 | Captures, Motion & Editorial | **Editorial chapter art & concept opener** | Set maritime atmosphere and frame a chapter’s central question | Panoramic WebP or annotated hybrid SVG | [ardora-at-sea.webp](../../src/chapter-art/ardora-at-sea.webp), [evidence-at-sea.svg](../../src/chapter-art/photorealistic/evidence-at-sea.svg) |

> **Auto-generated reference diagrams:** NED network, usage, and inheritance
> diagrams are generated automatically by `opp_neddoc` in
> [doc/build.py](../../build.py). Do not manually redraw NED reference graphs,
> and avoid raw Graphviz (`.. graphviz::`) in prose chapters where a styled
> ARDORA SVG gives clearer hierarchy and matches the book’s visual system.

---

## Shared ARDORA visual system

All book diagrams, plots, and interactive instruments share one cohesive visual
language anchored to ARDORA’s *Bioluminescent Atlas* identity and Sphinx build
hooks in [doc/conf.py](../../conf.py),
[doc/_static/ardora-book.css.jinja](../../_static/ardora-book.css.jinja), and
[doc/_static/instruments.css](../../_static/instruments.css).

### 1. Frameless 1:1 canvas, proportions, and sizing

ARDORA documentation is an online technical book whose reading column spans
`64rem` (`~952 px` max usable width on desktop) with `15–16 px` body prose
(`1rem` = `16 px` in *Atlas*, `0.9375rem` = `15 px` in the other three themes),
`14.7 px` figure captions, `13.8 px` table text, and `13 px` code blocks.

Author every new book and showcase SVG (Types 1–6) on a **transparent,
frameless canvas** at true **`1:1` CSS pixel scale** so diagram text sits
calmly below body prose (`12–14 px`, never louder than `15–16 px` paragraphs or
`17 px` `h3` headings) without scaling distortion:

| Element | Standard specification | Notes |
|---|---|---|
| **Standard 1:1 viewBox widths** | **Full-width:** `760–840 px` (rendered `1:1` up to `880 px`) · **Compact:** `540–640 px` · **Tall portrait:** `<= 640 px` | `svg_normalized_width()` in [doc/conf.py](../../conf.py) preserves SVGs whose median label size is `12–14 px` at exact `1:1` (`width = vw`), and gently normalizes undersized legacy SVGs or oversized plots toward `13 px` median labels (`0.75×`–`1.20×`, capped at `880 px`). Narrower windows scale figures smoothly via `max-width: 100%`, and readers can click any figure to open the full-size zoom lightbox. |
| **Horizontal layout density** | **Max 2–3 spacious columns** side-by-side in a single diagram (use stacked horizontal rows for 4+ stages) | Cramming 4+ narrow columns forces tiny text (`< 11 px`) and cramped icons. Prefer wider cards stacked vertically over tight multi-column grids. |
| **SVG background** | **Transparent** (no outer rectangle or card border), tight `8–12 px` outer margin | Blends seamlessly into all four Light Mode book themes (`Atlas`, `Observatory`, `Telemetry`, `Pelagic`) and prints cleanly. `svg_needs_light_surface()` adds a soft light card automatically in Dark Mode. |
| **Inner panel grouping (when needed)** | Optional clean white cards (`fill="#ffffff"`, `rx="9"`, `stroke="#cbdce6"` `1 px`, subtle `#mm-shadow`) for 2-panel comparisons or architectural host boundaries | Use inner panels only when structure genuinely needs grouping. Single-viewport plots and clean schematics can sit directly on the transparent canvas. |
| **Panel sub-headers** | Compact `A.` / `B.` headings inside multi-panel SVGs (`14.5–15.5 px` semibold `#0c2d48`) | Keep sub-headers inside multi-panel figures so the `.rst` caption can refer directly to `(A)` and `(B)`. Omit a redundant main figure title inside the SVG. |
| **Accent rail (optional)** | Left vertical bar `width="6"` to `7 px`, `rx="3"`–`3.5` | Use on stacked lanes or layer cards to bind category color without heavy fills. |
| **Standalone / interactive exceptions** | Framed `#fafdff` → `#ebf3f9` card (`rx="14"`, `#c9dbe7` stroke) + internal title | Reserve the framed outer card for **Type 7 interactive HTML instruments** (`.mpe-panel`) and **standalone external figures** (such as `README.md` hero diagrams outside `.rst`). |
| **Side-by-side auto-pairing** | Automatic only when compact SVGs remain legible | `group_adjacent_figures()` pairs adjacent SVGs only if median label size stays `>= 10.5 px` at `460 px` column width. |

### 2. Typography and label hierarchy

Diagram text should sit **just below body prose** (`12–14.5 px` at `1:1` vs.
`15–16 px` body text, `14.7 px` captions, and `13.8 px` table cells) so figures
feel editorial and calm rather than shouty—relying on **weight
(`400`/`500`/`600`)** and muted slate ink rather than oversized text or
micro-print to establish hierarchy.

Set the root SVG font stack to ARDORA’s crisp technical pairing (dropping
soft humanist fallbacks like `Lato` and wide `DejaVu Sans Mono`):

```xml
font-family="'IBM Plex Sans', Inter, 'Liberation Sans', 'Noto Sans', -apple-system, BlinkMacSystemFont, 'Segoe UI', Helvetica, Arial, sans-serif"
```

Use `'IBM Plex Mono', 'JetBrains Mono', 'Liberation Mono', ui-monospace, SFMono-Regular, Menlo, Consolas, monospace`
for NED/C++ identifiers, INI keys, port numbers, bit fields, and MMSI values.

> *Build-time SVG inlining & live theme fonts (`ardora_inline_svg = True`):*
> During HTML builds, `inline_figure_svgs()` in [doc/conf.py](../../conf.py)
> inlines standalone vector SVGs directly into the page (automatically
> namespacing internal IDs and scoping embedded `<style>` blocks). Rules in
> [ardora-book.css.jinja](../../_static/ardora-book.css.jinja) then bind
> inlined SVG text to the reader’s active theme (`var(--font-stack)` and
> `var(--font-stack--monospace)`—for example *Atkinson Hyperlegible Next* in
> Atlas, *IBM Plex Sans* in Observatory, *Inter* in Telemetry, and *DM Sans* in
> Pelagic), while keeping the source `.svg` files standalone with crisp local
> fallbacks (`IBM Plex Sans`, `Liberation Sans`, `Noto Sans`) when opened
> outside the site. Pass `-D ardora_inline_svg=0` to `sphinx-build` to disable
> inlining if needed.

| Role | Size (`1:1` px, `840 px` canvas) | Ratio to `16 px` prose | Weight | Color | Rules |
|---|---|---|---|---|---|
| **Panel / lane heading (`A.`, `B.`)** | `14.5–15.5 px` | ~0.91–0.97× | `600` (Semibold) | `#0c2d48` or semantic accent | Concise (2–5 words), clearly subordinate to `17 px` `h3`. Main figure title belongs in the `.rst` caption. |
| **Entity / curve names & key callouts** | `13.5–14.5 px` | ~0.84–0.91× | `500` (Medium) | `#103550` (or `#ffffff` on dark fills) | Visually matches `14.7 px` caption weight; prefer `500` over heavy `700`. |
| **Axis titles, arrow labels & descriptions** | `12.5–13.5 px` | ~0.78–0.84× | `400` (Regular) | `#103550` | Matches `13–13.8 px` code/table scale; keep **75–85%** of diagram text at Regular (`400`). |
| **Subtitles, ticks, legends & mono IDs** | `11.5–12.5 px` | ~0.72–0.78× | `400` (Regular) | `#4b6b82` | Hard floor **`11.5 px`** at `1:1` (never `8–10 px` print micro-type). |
| **Zone / medium micro-labels (`AIR`, `COAST`)** | `11–11.5 px` | ~0.69–0.72× | `600` (Semibold) | `#4b6b82` | Uppercase with `letter-spacing="0.06em"` for quiet spatial labeling. |
| **Numeric readouts & focal values** | `13–14.5 px` | ~0.81–0.91× | `500–600` | Semantic accent or `#103550` | Use `tabular-nums`, aligned decimals, and SI spacing (`1,400 B`, `7.173 s`, `12 kHz`). |
| **Math variables** | Match surrounding | — | `400` *Italic* | Inherit | Italicize single-letter variables (`t`, `d`, `c(z)`, `f`) while keeping units (`s`, `m`, `kHz`) upright. |
| **Matplotlib 1:1 parity** | `9.5–11.5 pt` (`12.7–15.3 px`) | ~0.79–0.96× | `400` / `600` | — | Size figures with `figsize=(8.4, 3.8)` (~`806 px` native) and `figures.mplstyle` (`font.size: 10.5`, `titlesize: 11.5`, `tick/legend: 9.5`) so plots render `1:1` alongside SVG diagrams. |
| **Standalone external title (exception only)** | `16–18 px` | ~1.00–1.12× | `700` (Bold) | `#0c2d48` | Used only in standalone non-`.rst` figures (e.g. `README.md`) and Type 7 `.mpe-panel` widgets. |

Always preserve live SVG `<text>` elements (`svg.fonttype: none` in Matplotlib).
Do not convert text to `<path>` outlines: outlined text breaks browser search,
screen readers, crisp rendering, and `doc/conf.py`’s text-based width
normalization.

### 3. Semantic maritime color palette

Use color semantically and consistently across the entire documentation so a
reader who learns the palette in Chapter 4 recognizes it immediately in
Chapter 50 and in the showcases.

#### Neutrals and surfaces

| Token | Hex | Role |
|---|---|---|
| Deep Navy Ink | `#0c2d48` | Titles, bold headings, primary geometry rays |
| Slate Marine Ink | `#103550` | Primary body labels, axis labels, tick labels |
| Harbor Slate | `#4b6b82` | Reading cues, secondary annotations, axis spines |
| Canvas Gradient | `#fafdff` → `#ebf3f9` | Outer figure card background (`#mm-canvas-bg`) |
| Border & Grid Mist | `#c9dbe7` / `#cbdce6` / `#d0e1ec` | Outer border, card strokes, subtle gridlines |
| Slot / Track Base | `#f1f7fa` / `#eef5fb` | Empty TDMA slots, table header bands, timeline tracks |

#### Semantic accent palette (5-color cycle + status)

| Semantic role | Primary hex | Dark / text hex | Soft tint fill | Gradient (`#mm-accent-*`) | Typical ARDORA meaning |
|---|---|---|---|---|---|
| **Maritime Blue** | `#2856a1` | `#204a91` | `#e8f2fb` | `#3568ba` → `#204a91` | Primary series, baseline/control, AIS/RF links, confirmations/ACKs, SOTDMA |
| **Acoustic Teal** | `#00776f` | `#006657` | `#e1f5f2` | `#0d9488` → `#076e66` | Underwater acoustic & optical links, forward data flow, successful delivery, RATDMA |
| **Signal Amber** | `#d98218` | `#ad501d` | `#fff7ea` | `#f09b28` → `#cf7610` | Multipath/reflected rays, announced reservations (ITDMA), caution, overlap hatching, Doppler/drift |
| **Alert Rust / Red** | `#a7470b` / `#c0392b` | `#a7470b` | `#fef2f2` | `#d26834` → `#ae400d` | Interrupted transfers, expired packets, collisions, failures, violated thresholds |
| **Pelagic Purple** | `#6d4c9e` | `#5d3f8f` | `#f3eefc` | `#7e5cb2` → `#5d3f8f` | VDE-TER / VDE-SAT satellite links, shore FATDMA, DTN / BPSec boundaries, 4th series |
| **Kelp Emerald** | `#1b835b` | `#146346` | `#e6f7ef` | `#29b17c` → `#1b835b` | Recovery, verification/extension stages, positive link margin |
| **Crimson (5th plot series)** | `#b93056` | `#962344` | `#fceef2` | — | Reserved for 5th categorical series in Matplotlib plots when unavoidable |

#### Environmental fills (for spatial & physics diagrams)

- **Sky:** `#e5f4fc` → `#cce7f6` → `#b6dcf0` (`#mm-sky-bg`)
- **Light water (schematics with dark text):** `#d7eef8` → `#b2d9ec` (`#mm-ocean-light`), waterline `#0284c7`
- **Deep water (split-level panoramas with light text):** `#0f6488` → `#0b4664` → `#06283d` (`#mm-ocean-bg`), seabed layers `#0c4056` and `#0a3147`, underwater link strokes `#91f6dd` / `#9fe7ff`, cable `#fdd270`
- **Coastal land / headland:** `#b8dfd0` → `#7bb6a1` (`#mm-shore-bg`), distant hills `#bedbd6`

#### Contrast rule

Maintain at least **4.5:1** contrast for text and **3:1** for data marks,
arrows, and borders. Avoid placing mid-tone amber (`#f09b28`) text on white;
use `#ad501d` or `#a7470b` for amber/rust text on light backgrounds.

### 4. Equipment icons and embedding workflow

Whenever a diagram shows a ship, buoy, AUV, relay, sensor, satellite, coast
station, or shore building, use the flat maritime icons in
`images/ardora/svg/flat/` rather than drawing ad-hoc shapes. Consistent
silhouettes let readers recognize network roles instantaneously across
chapters.

Standard workflow (canonical across all new diagrams and instruments):

1. Reference the icon with `<use href="#ardora-NAME" x="..." y="..." width="..." height="..."/>`,
   where `NAME` is the filename stem in `images/ardora/svg/flat/` (for example
   `cargo`, `ferry`, `buoy`, `sensor`, `relay`, `auv`, `satellite`,
   `coaststation`, `shore`, `bridge`, `underwater_dock`, `acoustic_modem`).
2. Embed the `<symbol>` definitions locally so the SVG works standalone inside
   `<img>` tags, GitHub previews, and PDF exports:

   ```bash
   python3 doc/embed_icons.py path/to/figure.svg
   ```

3. Keep icons clear of labels, arrowheads, data points, and axis ticks. On
   quantitative plots, place icons in the header strip or beside category
   labels—never on top of plotted values.
4. Keep every `id` unique within an SVG (no duplicate gradient or symbol IDs).

### 5. Light mode, Dark mode, print, and zoom viewer

- **Transparent frameless SVGs** (Types 1–6) blend directly into all four Light
  Mode themes (`atlas`, `observatory`, `telemetry`, `pelagic`) and print
  cleanly. In Dark Mode, `svg_needs_light_surface()` in
  [doc/conf.py](../../conf.py) automatically detects transparent dark-ink SVGs
  (those without a full-canvas background `<rect>`) and wraps them in
  `.ardora-svg-light-surface` (a soft rounded light backing), while
  [ardora-book.css.jinja](../../_static/ardora-book.css.jinja) keeps
  `.ardora-viewer` light-backed during modal zoom without forcing a white box
  over tinted Light Mode pages.
- **Framed interactive & standalone assets** (Type 7 `.mpe-panel` and external
  `README.md` SVGs) keep their explicit light card surface (`#mm-canvas-bg`) so
  they read consistently in either color scheme.
- **Raster simulator captures** (`qtenv*.webp` / `.png`) must provide a sibling
  `*-dark.*` capture whenever dark-mode contrast benefits; `add_dark_images()`
  pairs them automatically via `.only-light` and `.only-dark`.
- **Interactive zoom viewer:** Every `.. figure::` image opens in ARDORA’s
  built-in modal lightbox (`1×`–`8×` zoom) and displays the `<figcaption>`
  beneath the zoomed view. Ensure fine details (tick marks, small annotations,
  vector paths) stay sharp at `2×` zoom.

### 6. Sphinx directives, captions, and accessibility

- Use `.. figure::` (not bare `.. image::`) for all technical diagrams, plots,
  and screenshots so they receive styled left-accent captions and lightbox zoom
  support. Reserve bare `.. image::` with `:class: chapter-art` for decorative
  chapter openers.
- Write **meaningful `:alt:` text** (and SVG `<title>` + `<desc>` with
  `role="img" aria-labelledby="title description"`). Describe the relationship
  or numerical outcome, not *"Diagram of X"*.
- **Structure every `.rst` figure caption with a bold takeaway lead-in**
  followed by the reading cue, panel references `(A)`/`(B)` if applicable, and
  provenance (configuration, run/seed, or model assumption):

  ```rst
  .. figure:: sound-speed-refraction.svg
     :alt: Sound-speed profile decreasing from 1520 to 1488 m/s between 20 and 80 m bends Snell-law rays downward, leaving a buoy hydrophone at 470 m range and 18 m depth inside an acoustic shadow zone.

     **Why a shallow thermocline bends sound away from the buoy.** (A) A
     negative sound-speed gradient from 20 to 80 m. (B) Exact Snell-law rays
     refract downward, placing the buoy hydrophone (18 m depth) in a shadow
     zone despite an unobstructed straight-line path. Vertical exaggeration
     2.5×.
  ```

---

## Type-by-type design guidelines

### 1. Maritime scene & scenario topology

*Examples: [sea.svg](../../../showcases/maritime/sea.svg),
[acoustic-optical-scenario.svg](../../src/users-guide/maritime/acoustic-optical-scenario.svg),
[vdes-harbor-scenario.svg](../../src/users-guide/maritime/vdes-harbor-scenario.svg)*

**When to use:** Opening a chapter, tutorial step, or showcase to establish
*who is where*, *which medium connects whom*, and *which experimental
variants are being compared*.

**Design rules:**
- **Establish spatial grounding immediately.** Use a clean horizontal waterline
  separating sky (`#mm-sky-bg`) from water (`#mm-ocean-light` for schematic
  panels, `#mm-ocean-bg` for deep-water panoramas). For top-down harbour views,
  distinguish sea from coastline with `#mm-shore-bg` and gentle contour paths.
- **Keep link media visually unmistakable.** Use distinct color *and* dash
  patterns for different media on the same canvas (for example: AIS VHF dashed
  blue, VDE solid purple, acoustic dashed teal/cyan, optical translucent cone
  with solid blue-cyan axis, seabed cable thick gold).
- **Use multi-panel cards (A, B, C) for scenario progressions.** Give each panel
  a tinted header band (`#e8f2fb`, `#e1f5f2`, `#fff7ea`), an identical mini
  viewport box, and 3–4 compact parameter/model callouts below the viewport so
  the reader can compare scenarios column-by-column.
- **Anchor every entity with a crisp ARDORA flat icon + role label.**
  Size icons at **`56–64 px`** (~`6.5–7.5%` of an `840 px` `viewBox`) in
  full-width spatial scenes (`48–56 px` in schematics and timeline lanes;
  `38–44 px` in architecture card badges) with subtle `#mm-icon-shadow` on
  deep-water fills so vessel, buoy, and sensor silhouettes stay sharp without
  overpowering labels.
- **Avoid:** Mixing top-down and side-view perspectives inside the same panel;
  cluttering the ocean with decorative fish or wave patterns that compete with
  signal paths; omitting whether distances and depths are schematic.

---

### 2. Physics, propagation & geometry schematic

*Examples: [fresnel.svg](../../src/users-guide/maritime/fresnel.svg),
[paths.svg](../../../showcases/wireless/maritimepropagation/doc/figures/paths.svg),
[sound-channel.svg](../../src/users-guide/maritime/sound-channel.svg),
[sequential-ranging-trilateration.svg](../../src/users-guide/maritime/sequential-ranging-trilateration.svg)*

**When to use:** Deriving or illustrating physical mechanisms—two-ray
reflection, Fresnel clearance, radio horizon diffraction, optical beam spread
and field of view, sound-speed refraction, Doppler geometry, anchor
trilateration, or heading vs. course over ground.

**Design rules:**
- **Compute geometry mathematically, even when axes are exaggerated.** Place
  ellipses, ray intersections, grazing angles, and range arcs from exact
  equations in SVG coordinates (document the horizontal/vertical scale factors
  in an XML comment, as in `fresnel.svg`). Explicitly note any vertical
  exaggeration or omitted Earth curvature.
- **Use `#mm-ocean-light` (never dark navy) as the backdrop for mathematical
  overlays.** High-precision rays, dashed construction lines, angle arcs, and
  dimension arrows need high contrast and clean readability.
- **Distinguish primary paths from reference/detour paths:**
  - Direct / line-of-sight / true track: solid `#0c2d48` or `#2856a1` (`2.5–3.2 px`).
  - Reflected / refracted / detour / drifted path: dashed `#d98218` (`2.2–2.7 px`).
  - Physical zones (Fresnel zone, optical cone, uncertainty disk): translucent
    fill (`fill-opacity="0.20–0.32"`) with crisp `1.5–2 px` boundary stroke.
  - Dimension ticks and reference baselines: thin `#00776f` or `#4b6b82` dashed
    lines with end bars (`T`-caps).
- **Pair concrete numbers with symbols.** Show real worked values alongside
  variables (for example `Ship · 5 m`, `Shore · 100 m`, `118 m`, `r = 3.64 m`,
  `21.68 nW vs. 6.92 nW`) so the diagram verifies the prose calculation.
- **Avoid:** Unlabeled angles or axes; rotating text at steep unreadable angles
  (keep slope labels within ±20° or use horizontal callouts with thin leader
  lines).

---

### 3. Protocol exchange, timing & slot diagram

*Examples: [gateway-sequence.svg](../design/gateway-sequence.svg),
[ais-tdma-slots.svg](../../src/users-guide/maritime/ais-tdma-slots.svg),
[arrival.svg](../../src/users-guide/arrival.svg),
[exchange.svg](../../../showcases/vdes/terrestrial/doc/exchange.svg)*

**When to use:** Showing packet lifecycles across nodes, propagation vs.
transmission intervals, TDMA frame/slot reservations, MAC handshakes,
collisions, timeouts, and store-and-forward contact windows.

**Design rules:**
- **Choose the right time axis orientation:**
  - **Horizontal time (left → right)** for bit/frame durations, propagation
    shift, TDMA slots, MAC contention, and contact windows—where bar widths
    encode real durations.
  - **Vertical time (top → bottom)** for multi-node message sequence charts
    (lifelines)—where causal ordering across 3–5 participants is primary.
- **State whether time spacing is proportional or schematic.** Always include a
  footer note such as *"Simulation time increases downwards · Spacing is
  schematic"* on sequence charts, or an explicit millisecond/second scale bar
  on duration tracks.
- **Encode packet/message classes consistently:**
  - Data / forward payload: solid teal (`#00776f`).
  - Control / grant / acknowledgement: blue (`#2856a1`), dashed on return paths
    in sequence diagrams.
  - Reservation / scheduled / announced future slot: amber (`#f09b28` / `#d98218`)
    with curved announcement arc.
  - Collision / overlap / expiry / drop: rust (`#a7470b`) or diagonal amber-rust
    hatching.
  - Shore-controlled or satellite phase: purple (`#6d4c9e`).
- **Place equipment icons at the head of each lifeline or track** so the reader
  maps each lane to a physical station without scanning back and forth.
- **Mark critical timestamps exactly** (for example `12.825853 s` delivery vs.
  `13.465834 s` acknowledgement) when demonstrating a subtle ordering or race
  condition.
- **Avoid:** Crossing sequence arrows unnecessarily; cramming more than 5
  lifelines onto one diagram; drawing slanted propagation arrows with arbitrary
  slopes when propagation delay is actually the point (either draw to scale or
  mark the flight time explicitly).

---

### 4. Architecture, stack & pipeline diagram

*Examples: [maritime-stack-layers.svg](../../src/users-guide/maritime/maritime-stack-layers.svg),
[underwater-phy-pipeline.svg](../../src/developers-guide/maritime/underwater-phy-pipeline.svg),
[delivery-pipeline.svg](../../src/developers-guide/maritime/delivery-pipeline.svg)*

**When to use:** Showing layer boundaries, INET/ARDORA module composition,
queue ownership, packet encapsulation/decapsulation, signal/callback chains,
or visualization coordinate pipelines.

**Design rules:**
- **Use a consistent directional flow:**
  - **Bottom-to-top** for protocol stacks (Layer 1 PHY at bottom → Layer 4
    Application/Visualization at top), matching networking intuition.
  - **Left-to-right** for processing pipelines (input → stage → decision →
    output).
- **Use left-accented white cards (`width="8"` rail)** for stacked layers and
  **crisp bordered boxes with subtle tint fills** for submodules inside a
  single host or gateway boundary.
- **Name real ARDORA/INET module types accurately** (`AcousticPathLoss`,
  `VdeTerMac`, `BundleUdpCla`, `MarineDtnObservationSink`) in monospace or bold
  navy, and pair each module name with a plain-English phrase stating *what it
  owns or decides* (queue, timer, lease, freshness cutoff).
- **Show boundaries explicitly.** Draw dashed container boxes around host,
  interface, or trust boundaries (for example ship vs. coast station vs. shore
  bridge, or BPSec security boundaries).
- **Limit nesting to two levels.** If a submodule needs an internal state
  machine or detailed queue trace, give it its own focused diagram.
- **Avoid:** Spaghetti connectors crossing over boxes; raw UML class clutter
  (leave class hierarchies to Doxygen/`opp_neddoc`); unlabeled arrows (every
  arrow should tell you *what moves*: packet, signal, control primitive, or
  state query).

---

### 5. Decision map, roadmap & workflow

*Examples: [learning-path.svg](../../src/learning-path.svg),
[acoustic-model-selection.svg](../../src/users-guide/maritime/acoustic-model-selection.svg),
[contribution-workflow.svg](../../src/contributors-guide/contribution-workflow.svg),
[study-lifecycle.svg](../../src/researchers-guide/study-lifecycle.svg)*

**When to use:** Helping a reader decide *which model to pick*, *which chapter
or track to follow*, *where to look when debugging*, or *which steps govern a
study or contribution*.

**Design rules:**
- **Organize around reader questions, not internal taxonomy.** Number stages
  clearly (`1`, `2`, `3`...) and title columns or branches with questions
  (*"1. How does sound reach the receiver?"* → *"2. What does the modem do?"*).
- **Use a 3–5 stage horizontal progression** (or a 2-column decision matrix)
  inside white shadowed cards with color-coded top header bands.
- **Give every option a clear trigger and destination.** Each card should carry
  at most three short lines: (1) model/stage name, (2) distinguishing mechanism,
  and (3) the concrete question it answers or pill badge naming the target
  guide/config (`tutorials/maritime`, `TimeIndexedChannel`).
- **Keep connectors orthogonal and sparse.** Prefer a single clear left-to-right
  spine or bridge arrow between decision columns over tangled diamond flowcharts.
- **Avoid:** Walls of prose inside boxes (keep lines under ~45 characters);
  more than 5 stages in a single horizontal row (wrap into a 2-row grid or
  simplify).

---

### 6. Analytical & simulation data plot

*Examples: [acoustic-physics-curves.svg](../../src/users-guide/maritime/acoustic-physics-curves.svg),
[request-latency.svg](../../../showcases/vdes/terrestrial/doc/request-latency.svg),
[paired.svg](../../src/researchers-guide/paired.svg)*

**When to use:** Showing analytical physics curves (Thorp, Wenz, Beer–Lambert),
benchmark/showcase measurements, latencies, time-series state changes,
multi-seed summaries, ECDFs, spatial trajectory errors, or field-vs-model
comparisons.

**Design rules:**
- **Start from ARDORA’s Matplotlib style sheet:** apply
  [showcases/maritime/figures.mplstyle](../../../showcases/maritime/figures.mplstyle)
  so fonts, ink (`#103550`), muted spines (`#4b6b82`), top/right spine removal,
  subtle gridlines (`#c9dbe7`), color cycle
  (`#2856a1`, `#00776f`, `#ad501d`, `#6d4c9e`, `#b93056`), and live SVG text
  (`svg.fonttype: none`) match automatically.
- **Keep book plots frameless and transparent** (`savefig.transparent: True`),
  putting the takeaway title and reading cue in the `.rst` figure caption and
  retaining only compact panel labels (`A.`, `B.`) inside multi-panel SVGs.
  Place any optional equipment icons beside category labels or panel headers,
  clear of all plotted data.
- **Choose the most honest chart geometry:**
  - Continuous analytical functions → smooth curves (`1.8–2.4 px`), direct
    curve labels, log axes clearly indicated in both ticks and cue.
  - Discrete state/queue/battery evolution → step plots (`drawstyle="steps-post"`)
    over bounded observation intervals.
  - Transfer/task timing milestones → horizontal timeline bars with distinct
    milestone markers (teal diamond = delivery, blue circle = confirmation,
    rust cross = interrupted/failed) and aligned numeric readout columns on the
    right (as in `request-latency.svg`).
  - Multi-seed experiments → show individual seed points alongside the mean or
    median and explicit uncertainty intervals (state `n`, seed set, and interval
    definition—e.g., 95% CI, IQR, or min–max). Never plot a bare bar chart of
    means that hides bimodal failures or variance.
  - Field vs. simulation comparisons → plot residuals or matched pairs directly
    with reference `y = x` or zero-error line and explicit missing-record counts.
- **Keep axes honest and scannable:**
  - Label every axis with quantity **and** unit in parentheses or brackets
    (`Frequency (kHz)`, `Absorption α(f) [dB/km]`, `Noise PSD [dB re 1 µPa²/Hz]`).
  - Start bar and count axes at zero. If a line plot zooms into a narrow range,
    make the axis range unmistakable.
  - Use consistent axis scales across side-by-side comparison panels.
- **Embed provenance:** record the configuration name, seed set / run number,
  and generator script path in the figure caption, subtitle, or adjacent prose.
- **Avoid:** 3D bar/pie charts; dual y-axes unless physically coupled and
  color-matched to their curves; rainbow/jet colormaps (use perceptually
  uniform sequential or diverging palettes such as `viridis`/`cividis` or
  ARDORA blue-teal-amber scales); rasterizing vector plots.

---

### 7. Interactive explanatory instrument

*Examples: [acoustic.html](../../src/instruments/acoustic.html),
[contact.html](../../src/instruments/contact.html),
[arrival-times.html](../../src/users-guide/maritime/arrival-times.html)*

**When to use:** When understanding depends on exploring a parameter boundary
or trade-off interactively—such as acoustic absorption vs. frequency, optical
turbidity cutoffs, contact window capacity, or propagation-induced collisions—
and translating the explored settings into a runnable `omnetpp.ini` snippet.

**Design rules:**
- **Reuse [doc/_static/instruments.css](../../_static/instruments.css) and
  [doc/_static/instruments.js](../../_static/instruments.js).** Keep the
  `.mpe-panel` light canvas (`color-scheme: light`) so controls, accent rails,
  and embedded SVGs stay visually identical to static book figures in both
  light and dark themes.
- **Match ARDORA’s calculation rules exactly.** Formulas must agree with the
  simulator’s boundary semantics (for example, exclusive contact close times
  and exact freshness cutoffs) and warn clearly when inputs leave the model’s
  validity range (for example acoustic band outside `1–50 kHz`), disabling copy
  actions for invalid states.
- **Pair every slider with a live numeric readout and explicit unit**, using
  `tabular-nums` so numbers never jitter while dragging. Include a **Reset**
  button and, where relevant, an expandable/copyable `omnetpp.ini` export box.
- **Design for keyboard and narrow screens.** Every control must be reachable
  via Tab/arrow keys with visible focus rings (`#2856a1`), live regions for
  status updates, and responsive wrapping tested at both `390 px` mobile width
  and full desktop reading width.
- **Embed maritime icons cleanly** using `doc/embed_icons.py` in a shared
  inline `<svg>` definition block.
- **Avoid:** External CDN dependencies, framework bundles, or unlabeled magic
  numbers; silent clamping when a user enters an out-of-range combination.

---

### 8. Simulator capture (Qtenv 2D & OSG 3D)

*Examples: [qtenv.webp](../../../showcases/vdes/terrestrial/doc/qtenv.webp) +
[qtenv-dark.webp](../../../showcases/vdes/terrestrial/doc/qtenv-dark.webp),
[qtenv-underwateroptical.png](../../src/users-guide/maritime/qtenv-underwateroptical.png)*

**When to use:** Showing readers what an ARDORA network actually looks like in
OMNeT++ Qtenv or OpenSceneGraph 3D—verifying spatial layout, visualizer
overlays (wavefronts, optical cones, satellite links, ENC charts), or
debugging cues in the GUI.

**Design rules:**
- **Follow the deterministic Fusion capture setup** in the Qtenv capture
  section of [contribute.md](contribute.md): always use Qt’s **Fusion** style
  with a reset standard palette, `QT_FONT_DPI=96`, and `QT_SCALE_FACTOR=1`
  inside a temporary `HOME` directory so desktop themes never leak into
  captures.
- **Crop tightly to the canvas and relevant inspector panels.** Eliminate
  unrelated window chrome, empty gray margins, or cluttered toolbars unless a
  GUI widget itself is the teaching point.
- **Lock camera, zoom, scale, and window dimensions across paired runs** so
  readers can compare two scenarios without re-orienting.
- **Provide light and dark variants when needed:** save the primary capture as
  `<name>.webp` (preferred for smaller lossless/high-quality files) or
  `<name>.png`, and an optional dark-theme variant as `<name>-dark.<ext>`.
  `doc/conf.py` automatically pairs them for Furo’s light/dark toggle.
- **Keep captures crisp at full column width.** Target `1200–1600 px` width
  for full-width captures so `2×` lightbox inspection stays legible. Never let
  auto-pairing squeeze Qtenv captures into narrow side-by-side columns (names
  containing `qtenv` are already excluded by `doc/conf.py`).
- **Avoid:** JPEG compression artifacts on crisp UI text and lines; capturing
  mid-animation blur when a clean paused simulation instant tells the story
  better; omitting the exact configuration name, run number, and simulation
  time in the caption.

---

### 9. Animation, packet replay & A/B video

*Examples: [terrestrial-packets.mp4](../../../showcases/vdes/terrestrial/doc/terrestrial-packets.mp4),
[silent-line.mp4](../../../showcases/underwater/silentline/doc/silent-line.mp4),
[night-watch.html](../../../showcases/nightwatch/night-watch.html),
[demo.html](../../../showcases/maritime/demo.html)*

**When to use:** When temporal dynamics—wavefront travel, hidden-node
collisions, satellite elevation passes, routing suppression, or synchronized
control-vs-variant comparisons—cannot be grasped from one or two static frames.

**Design rules:**
- **Keep clips short, purposeful, and paced for comprehension:** typically
  `10–40 s`. Hold briefly (`1–2 s`) on the opening state and on the decisive
  outcome so readers can orient before motion starts and inspect the final
  state before playback ends.
- **Encode for universal browser playback:** H.264 (`libx264`), `yuv420p` pixel
  format, progressive scan, `faststart` (`-movflags +faststart`), no unneeded
  audio track, crisp 16:9 or canvas-native aspect ratio (`1280×720` or
  matching Qtenv geometry) at `24–30 fps`.
- **Keep simulation time visibly stamped** in the recording (clock readout or
  timeline bar) so the reader can cross-reference timestamps with the prose and
  result tables.
- **For A/B comparisons, synchronize time and framing.** Lock identical camera
  bounds, color coding, and clock alignment between baseline and variant runs
  (as in *Night Watch* and `demo.html`).
- **Place an explicit caption paragraph immediately after `.. video::`** naming
  the configuration, run number, and the two or three key moments to watch for.
  (The Sphinx video directive does not render figure captions on its own.)
- **Avoid:** Recording long idle stretches with nothing happening on screen;
  fast unannotated scrubbing; omitting a static figure or summary table for
  readers viewing printed or offline text.

---

### 10. Editorial chapter art & concept opener

*Examples: [ardora-at-sea.webp](../../src/chapter-art/ardora-at-sea.webp),
[ch-maritime.webp](../../src/chapter-art/users-guide/ch-maritime.webp),
[evidence-at-sea.svg](../../src/chapter-art/photorealistic/evidence-at-sea.svg)*

**When to use:** At the opening of a book chapter or contributor guide to
create maritime atmosphere, anchor the physical setting, and make the chapter’s
opening paradox memorable.

ARDORA uses two distinct editorial sub-types—never blend them haphazardly:

#### 10a. Panoramic chapter opener (`.webp`)
- **Aspect ratio:** `2.5:1` wide panorama (for example `2400 × 960` source,
  compressed cleanly to WebP), embedded with `.. image::` and
  `:class: chapter-art` `:width: 100%`.
- **Art direction:** Cohesive Atlantic/Galician maritime aesthetic—hand-painted
  digital gouache with midcentury science-magazine clarity, rich marine indigo
  and turquoise water, warm saffron/vermilion/ivory highlights on seaworthy
  equipment, layered coastal depth, and subtle luminous bioluminescent or
  signal-arc storytelling woven naturally into the scene.
- **Zero lettering inside the artwork.** No text, numbers, UI chrome, arrows,
  icons, inset panels, or logos. Keep principal subjects comfortably inside all
  four edges so responsive crops never slice a buoy or vessel.
- **Store the generation brief** in a sibling `<name>.prompt.txt` file for
  style continuity across chapters.

#### 10b. Annotated visual-question strip (hybrid `.svg` in `doc/src/chapter-art/photorealistic/`)
- **Aspect ratio:** `3:1` banner (`viewBox="0 0 900 300"`), combining an
  embedded WebP illustration with crisp vector overlays (signal waveforms,
  arrows, `?` markers) and 2–4 very short callout phrases (`24–26 px` bold
  `#05395b` / `#a33807` with white halo `stroke="#fff" stroke-width="6"
  paint-order="stroke fill"` for guaranteed legibility over textured scenes).
- **One question, minimal copy.** Callouts should frame the puzzle (*"Standard
  frame"* → *"Assumed error rate"* → *"At sea?"*), never turn the banner into a
  dense technical diagram.
- **Always supply `role="img"`, `aria-label`, `<title>`, and `:alt:` text**
  that states the conceptual contrast clearly.

---

## Pre-publication review checklist

Before committing any new or revised figure, inspect it both at **normal HTML
reading width** and at **`2×` zoom** (and in both **Light** and **Dark**
themes via `make preview-manual`):

### Visual craft & layout
- [ ] Single clear question/takeaway answered; bold lead-in title and reading
      cue sit cleanly in the `.rst` caption (no duplicated title inside book
      SVGs).
- [ ] Transparent frameless SVG canvas for Types 1–6 (no redundant outer box);
      uses ARDORA’s `IBM Plex Sans` / `Inter` / `Liberation Sans` live `<text>`
      stack and semantic maritime palette. (Framed `#mm-canvas-bg` card used
      only for Type 7 instruments or standalone external figures.)
- [ ] Zero overlapping labels, clipped strokes, crooked alignments, or cramped
      edges; `1:1` labels sit cleanly at `11.5–15.5 px` (subordinate to `15–16 px`
      body prose) with proportionate (`38–64 px`) equipment icons.
- [ ] Maritime equipment uses embedded icons from `images/ardora/svg/flat/` via
      `python3 doc/embed_icons.py`—no duplicate SVG IDs and no external file
      references.

### Scientific & technical accuracy
- [ ] Every axis, curve, bar, and annotation states exact units, reference
      levels (e.g., `dB re 1 µPa`), and whether spacing is to scale or
      schematic.
- [ ] Numerical labels match the cited simulation configuration, run/seed, or
      analytical formula; single runs are distinguished from multi-seed
      summaries.
- [ ] Dual-encoded distinctions remain intelligible in grayscale and for
      color-vision-deficient readers.

### Integration & build verification
- [ ] Checked in Light Mode, Dark Mode, and mobile width (`~390 px`).
- [ ] Accessible `:alt:` text, SVG `<title>`/`<desc>`, and active caption
      provided (or adjacent caption paragraph for `.. video::`).
- [ ] Generator script or sibling `.prompt.txt` committed alongside the asset
      when applicable.
- [ ] `make check-project` and `make check-manual` pass with zero warnings.
