# whisker — design

**2026-11-11: the charter changed (D16).** whisker is to be a complete GUI
system, and everything in §1–§7 is its bottom layer, drawing. §8 is the
toolkit above it, proposed and not built. Read §8 with D16 before taking
anything earlier as a statement of what whisker is *for*.

**Status:** **Both functions are built** (`src/whisker.h`, 2026-09-30).
Iteration 1 is done. All eight
done-criteria in §5 pass — the suite, the XML check, the pixels through RV-9's
own rasteriser, the module build with its position-independence check, and the
last one, which is a person looking at the pictures: Matthew, 2026-09-30, on
the column, the pressed button and the row.

**It has run on the board, 2026-10-02.** `wflick` and `wcompose` are committed
in RV-9's tree and both draw what they claim; the clipped repaint of one stack
leaves the other untouched and the band comes back carrying the scene rather
than the device colour. The comparison that was the point of `wflick` — it
against hand-written `flick`, same panel, same session — is in
`docs/rv9-answers-2026-10-02.md` §2: a full draw of 79 ms against 57, a press
of 32 against 19, and two thirds of that difference is geometry rather than
whisker, because the tree gives the button 64 rows where `flick` chose 48 by
hand. The run also produced the one finding in this document that whisker
could not have reached on the host: §5's note on what a sink costs in stack.

**Iteration 2's `hit` is built too** (§5b), and for the reason §5b gives: it
needs no panel either, and board time in October is the scarce thing. Its six
criteria pass, including the one the others are worthless without — a point in
a gap is nothing at all, asserted at the pixels as well as in the return value.
What is left of iteration 2 is not whisker's: **an RV-9 touch driver, which
does not exist**, and then the measurement nobody has taken. **All six decisions in §4 are ratified**
(Matthew, 2026-09-29); `docs/decisions.md` is the ledger. `hit` is iteration 2,
when the panel arrives.

Revised 2026-09-29 against `docs/rv9-answers.md`, the RV-9 session's reply to
`docs/rv9-review.md`. Thirteen of sixteen claims stood; the corrections are
folded in here rather than left in the answers for a reader to reconcile.

Where this document says **measured**, it means somebody ran it and the source is
named. Where it says **propose** or **argue**, it is reasoning and may be wrong.

---

## 1. The thesis

A window you write SVG to needs no graphics API. RV-9 established that: `/w0` is
a path, a picture is a stream of bytes, and `cat picture.svg > /w0` puts it on
the screen. What such a window cannot do is tell you **which thing the user
touched**, because it holds a document, not a set of objects.

So the missing layer is small and it is two pure functions. Both are now
settled — the second by hardware (§2.6, D0):

```
render(tree)        -> SVG text
hit(tree, x, y)     -> the id of the widget at that point, or nothing
```

Everything stateful — the framebuffer, the touch controller, the event loop —
stays with the host. whisker never allocates a pixel and never reads a device.

That shape is chosen for a reason: **both functions are testable with no
hardware, no display and no toolkit.** A tree in, text out; a point in, a name
out. The host harness already exists on the RV-9 side and renders to PPM.

---

## 2. The ground this stands on

### 2.1 What RV-9 already has (measured)

Source: `~/development/esp32/rv9`, read 2026-09-29.

| Component | Size | Note |
|---|---|---|
| `components/rv9_io/src/drv_svgwin.c` | 1,335 lines | the `/w0` device; SVG in, picture out |
| `components/rv9_io/src/raster.c` | 306 lines | banded rasteriser, **zero ESP dependencies** |
| `components/rv9_io/src/font.c` / `font.h` | — | text drawing |
| `tools/hosttest/` | `render.c` 62, `path_test.c` 180, `scale.c` 242 | builds the renderer **natively**, asserts, writes PPM |

Two design decisions in that driver matter here, both quoted from its own header:

- *"The document is held as text and re-read once per band... So the SVG source
  **is** the display list: there is no compiled form to build, size, or keep in
  step with the source it came from."*
- *"SVG, and deliberately not CSS: presentation attributes only... A style
  language would mean a cascade, a selector engine and a box model, which is an
  enormous amount of machinery to arrive back at 'this shape is red'."*

**whisker adopts both.** They are not RV-9 quirks to work around; the second is
the reason this project is small enough to finish, and the first is why there is
no retained tree to keep in sync.

**And the third thing it already has, which the renderer cannot be written
without: text metrics that are exactly computable.** One fixed-width face, no
families, and every number a layout needs is a constant in `font.h`
(`review-2026-09-30.md` §3.5, measured against rendered ink):

| | |
|---|---|
| advance per character | `font_size * RV9_GLYPH_W / RV9_GLYPH_H` — that is `font_size / 2` |
| cell top, from the baseline `y` | `y - font_size * RV9_FONT_BASELINE / RV9_GLYPH_H` — `15/20` |
| cell height | `font_size` |
| glyphs that exist | 32..126; anything else advances a cell and draws nothing |
| leading and trailing space | **stripped before measuring or anchoring**, so `"  OK  "` and `"OK"` are the same width |

So whisker can size a label, centre it and truncate it to fit in 32-bit integer
arithmetic, with no font API and no device. And `text-anchor="middle"` is
honoured against that same advance box, so centring a button label costs **one
attribute** rather than a computed `x` — which is also the cheaper thing to
emit. RV-9's `reference.md` §9 is the citable form.

### 2.2 The performance already measured on the board

From RV-9's `docs/roadmap.md`, *"Open — damage tracking, before the GUI direction"*,
measured with `tools/hosttest/scale.c` and on the C5 at 320×172:

- full redraw **56 ms**; press **19 ms**; release **19 ms** — so **acknowledging**
  a tap costs **38 ms of work** against 56 for one full frame, with band
  clipping (`RV9_SVG_SS_ROWS`) — but the **latency** a finger waits for is
  **19 ms**, the press alone. The release repaint happens after the finger has
  lifted. **19 ms is the perceived-response budget; 38 ms is the cost budget**,
  and spending 38 against a responsiveness target is twice as pessimistic as
  the hardware deserves. At 1024×600: ~33 ms perceived, ~66 ms of work.

  **These were 59 / 15 / 15 and a 30 ms tap until 2026-09-29**, and the
  correction is worth more than the number. The old figures were measured on a
  clipped repaint that was **visually wrong**: `flick`'s pressed and normal
  documents held only the button, and a band is cleared to the *device*
  background before anything is drawn into it, so the rows either side came back
  black and the scene's background was gone. Two black strips, on every run, for
  as long as `flick` had existed. Fixed in RV-9; see `rv9-answers.md` §1.3 and
  §2.3 of this document's review.

  **And whisker's own panel costs more than the hand-written one, 2026-10-02.**
  `wflick` draws `flick`'s three draws from a widget tree, and on the same
  panel in the same session: full **79 ms** against 57, press **32 ms** against
  19, release **28 ms** against 19. That press is **over the 19 ms perceived
  budget**, so it is worth saying exactly where it goes. RV-9's session
  measured two thirds of it as *geometry rather than whisker*: the tree gives
  the button **64 rows** where `flick` chose 48 by hand, and per band the two
  are 4.1 ms against 3.2 ms. The remaining third is whisker's — about 1 ms a
  band on a document that is longer because it carries ids and a backing.

  The tension is real and it is not a defect to fix in the emitter: 64 rows is
  what `tools/evidence/finger_size/` measured as a comfortable target and §5
  defaults to deliberately. **A comfortable finger target costs bands**, and
  that is the trade, stated here so it is not rediscovered as a performance
  bug. A caller that wants `flick`'s latency can ask for `flick`'s button
  height; what whisker must not do is make 48 the default because it measures
  better.

  **And of that, almost none is whisker.** Measured 2026-10-04
  (`tools/evidence/profiles/`… `tools/evidence/tap/`): of the work one press
  causes, `hit` and `rows` are immeasurably small, whisker's emitter is **0.7 %**
  at 320×172 and **0.2 %** at 1024×600, and the window's parse-and-rasterise is
  the other **99 %**. The absolute microseconds are a development machine's and
  are not quoted; the share is what transfers, since both halves are integer
  code doing the same work either side.

  **So whisker's cost is the document it writes, not the code that writes it.**
  Terseness is a frame-budget requirement because *parsing* is paid once per
  band — not because emitting is slow. This also settles the `wflick`/`flick`
  gap above without another board run: 32 ms over 8 bands is 4.0 ms a band
  against `flick`'s 3.2 over 6, and the per-band difference is 342 bytes
  re-parsed against 146. None of it is whisker executing.

  **Read `modules/flick/flick.c` before quoting this.** It times *three draws*,
  not an input round trip: the whole window, then the button's rows in a pressed
  colour, then the button's rows back to normal. Its own header says *"2 and 3
  together are what a person experiences as one tap."* **No tap has ever been
  measured end to end** — the touch panel arrives in October (§2.6) — so what is
  known is what it costs to *answer* one, which is the number that was in doubt.
- ~~widening to 1024×600 costs only **1.7×**, so a tap is about **66 ms** against
  ~640 ms for a full screen~~ — **both measured and both wrong, 2026-10-11.**
  `flick > /w0` on the real 1024×600 panel: a **full screen is 175 ms** and a
  **tap is 5 ms** (3 press + 2 release). The old pair was never measured; it was
  extrapolated from host band timings, scaled for width, then for board, then
  implicitly for clock, and the pessimism compounded at each step. The full
  screen is 3.7× better than the figure this document carried and the tap is an
  **order of magnitude** better. RV-9 found it, and also found `module.h`
  quoting the same pair with the word *"measured"* beside it.

  **What survives, and harder than before:** 5 ms against 175 is a factor of
  **thirty-five**, so repainting only what changed is not an optimisation on
  this board — it is the difference between interactive and not.
- 1024×600 costs **24,576 bytes** of buffers and 2.9× the time of 320×172 for
  11.2× the pixels. *Resolution is not the problem.*
- the C5 is about **96×** slower than the host on `pic.svg` (82 ms vs 0.85 ms).

RV-9's own conclusion, which whisker takes as its budget: **"tap-to-act with a
flash to confirm is affordable today."** A retained object tree with per-object
bounding boxes is an optimisation for later, not a gate.

**The consequence for whisker's design, corrected after reading the driver.**
An earlier draft of this document said `render` must emit *"a fragment for one
widget"*. That is wrong, and the real mechanism is both simpler and more
constraining.

`RV9_SVG_SS_ROWS` is a **setstat carrying a row range**, stored as
`clip_y0, clip_y1` — *"rows the next document should repaint"*. You then write a
**complete SVG document**, and only the bands covering that range are rasterised
and pushed. There is no partial XML anywhere. `flick` does exactly this: its
`PRESSED` and `NORMAL` strings are whole `<svg>` documents with the same
`viewBox`, containing **only the button** — because nothing outside the clipped
rows would be drawn from them anyway.

So what whisker needs is not a fragment but:

```
render(tree)             -> a complete SVG document of everything
render(tree, ids, n)     -> a complete SVG document, same viewBox, containing
                            only what intersects those widgets' rows
rows(tree, ids, n)       -> the device row range to hand RV9_SVG_SS_ROWS
```

A **set** of ids rather than one, because a real interface changes more than one
widget at a time and the single form cannot be retrofitted once callers have
written loops around it. See §5.

**And the sharp part: clipping is vertical only.** There is no horizontal clip,
so repainting a widget repaints **the full width of its rows**, and the band is
first cleared to the *device* background (`rv9_raster_clear(&b, s->bg)`, the
`OPT_BG` descriptor option) — not to whatever the scene had drawn there. Anything
sharing rows with the widget, and any background the scene painted, must be in
that second document or it disappears.

**Confirmed, and it was a live bug rather than a hazard** — `rv9-answers.md`
§1.3. The rule is now on `RV9_SVG_SS_ROWS` in RV-9's `module.h`: *a clipped
document must carry every pixel of its rows.* And a refinement that matters
because it does not grow with screen height — **the backing covers the clipped
rows, not the screen.** A full-width rect over the widget's rows is 59 bytes; a
full-screen one is bytes re-parsed once per band for pixels outside the clip.

**Vertical-only is a software choice, not a hardware limit.**
`rv9_panel_blit` already takes `x0` and `x1`; what makes clipping vertical is
that the *rasteriser* works in full-width bands. RV-9's roadmap names horizontal
clipping as a future gain. So `rows(tree, ids)` should be able to become
`bounds(tree, ids)` without the widget model changing.

**Two further facts from the driver, either of which is a silent bug:**

- **The row range is in *device* rows, not viewBox units.** The driver compares
  the clip against the panel height while the document is in whatever `viewBox`
  it declares. Get the device size from `getstat(RV9_GS_SIZE)` on `/w0`, which
  returns **pixels, not characters**. A whisker that assumes viewBox == device
  works at 320×172 and clips the wrong strip at 1024×600. But note what that
  getstat *cannot* answer: **"is this a window"**. It is the generic
  how-big-is-this code and RBF answers it with a file's length, so
  `wflick > /r0/x` laid itself out on a 0×0 screen and wrote nonsense — found
  by RV-9's session on 2026-10-02, and present in all three of whisker's module
  examples because theirs were taken from them. The probe is
  `setstat(RV9_SVG_SS_ROWS)` with 0,0, which only `svgwin` answers and which
  means "all of it", so asking changes nothing.
- **The clip is snapped outward to 8-row band boundaries**, and a reversed range
  is refused with `RV9_IO_ERR_INVAL` rather than clamped. So `rows` need not be
  band-aligned, but a widget straddling a boundary repaints that whole band —
  **aligning widget heights to multiples of 8 is free and saves a band each.**
- **The clip is one-shot.** `render()` sets `clip_y0 = clip_y1 = 0` after every
  document, so the protocol is setstat-then-write, *every time*. A caller that
  sets the range once and writes twice gets a full redraw the second time.

**How much a row actually costs — measured, and less than this document
assumed.** Three buttons as a column and as a row, each repainting one button
correctly (carrying its rows' backing), 300 repeats on the host:

| | 320×172 | 1024×600 |
|---|---|---|
| full frame | 0.343 ms | 2.750 ms |
| repaint one of a **column** | 0.073 ms (21 %) | 0.676 ms (25 %) |
| repaint one of a **row** | 0.129 ms (38 %) | 1.047 ms (38 %) |
| **row ÷ column** | **1.77×** | **1.55×** |

**A row costs about 1.7× a column and both are a fraction of a frame** — roughly
7 ms against 12 ms on the C5 at 320×172, against a 38 ms budget. The price of a
row is real and is paid in *document bytes*, since siblings sharing rows must all
appear in the repaint; it is not paid in bands. §4.3 is settled accordingly:
rows are allowed.

**A second cost, from the same source:** *"Every band still re-parses the whole
document, so the saving is in bands not in parsing."* Parse cost therefore scales
with document **size** even when repainting 48 rows. Terse emission is not only
about the 4 KB ceiling in §2.3 — it is paid again on every band of every
repaint.

### 2.3 The ceilings that do not move with screen size

`SRC_MAX` 4,096 · `MAX_PTS` 256 · `MAX_CONTOURS` 64 · `MAX_DEPTH` 8 —
and since 2026-10-02 these are **askable** rather than copied, through
`getstat(RV9_SVG_GS_LIMITS)`. Ask, because two of the four have already
moved under whisker's feet once.

**4 KB of SVG is the real constraint on how much interface fits on a screen**, and
it is whisker's to respect. A widget set that emits verbose SVG will hit this
long before it hits the frame budget. Terse output is a design requirement, not
an optimisation.

**But respect it for the right reason.** `SRC_MAX` is one `rv9_alloc` in
`svgwin_open` and is raisable in a line (`rv9-answers.md` §2.2). The cost that
does not go away is **time, and it is paid once per band**: measured on the host
at 320×172, a full frame is about **0.34 ms + 0.00036 ms per byte**, so a
document that fills `SRC_MAX` costs roughly **2.5× a terse 1 KB one** — at any
clip, because every band re-parses the whole document. Terseness is a *frame
budget* requirement, not a memory one.

**And it does not scale with the screen, which inverts the usual assumption.**
1024×600 is 11.2× the pixels of 320×172 and the **same 4 KB of description**.

**This section used to go on to predict that `SRC_MAX` would therefore be "the
binding constraint on the P4". Measured 2026-10-03, with whisker's own
emitter, that is wrong** (`tools/evidence/p4_panel/`). It needed no board: how
many bytes a tree emits is a property of the tree and the emitter, and both
were already here. The earlier reasoning was done before the emitter existed
and against hand-written SVG.

| a realistic panel at 1024×600 | bytes of 4,096 |
|---|---|
| a readout of 20 values, two columns | 1,026 |
| a settings form — 6 labelled fields and two buttons | 1,286 |
| a launcher — 15 buttons in a 3×5 grid | 1,728 |
| a text-entry screen — a field and 36 keys | 3,541 |

And a **whole screen filled** with a single column of buttons never binds
either — 8 at finger size is 976 bytes, and even 24 crammed in at 16 rows each
is 2,662. **The screen runs out before the budget does.**

**What binds is density, not size.** A column cannot put more than a couple of
dozen controls on a screen; a grid can, and that is where the ceiling is:

| grid | controls | bytes |
|---|---|---|
| 5×5 | 25 | 2,707 |
| 6×6 | 36 | 3,803 |
| 6×8 | 48 | **5,025 — over** |

**So the ceiling is about forty controls visible at once, and only a grid gets
you there.** Which means the one realistic panel that approaches `SRC_MAX` is a
**keyboard** — and that is not a coincidence, it is the same fact from the
other side: a keyboard is the densest grid an interface has.

Treat it as a **device property to ask about, not a constant**: it will differ
between the two boards. There is a getstat for it now — RV-9 added
`RV9_SVG_GS_LIMITS` on 2026-10-02, reporting all four ceilings into an
`rv9_svg_limits_t`, after this document observed that none of them appeared in
any RV-9 document at all:

```c
rv9_svg_limits_t l;
env->getstat(w0, RV9_SVG_GS_LIMITS, &l);   /* src_max, pts_max,
                                              contours_max, depth_max */
```

**And going over it is not truncation — it is a lost picture, and it used to be
a lost window.** Until 2026-09-30 a document past `SRC_MAX` wedged `/w0` for the
life of the open path, silently: the bytes were dropped, so the `</svg>` that
ends a document could never land in the buffer again (`review-2026-09-30.md`
§3.2). RV-9 now drops the document and logs it, *"because half a picture is a
silent wrong answer where an unchanged screen plus a log line is a legible
one"*.

**So `render` needs a byte budget and a refusal, not an assertion in a test that
a realistic panel happens to fit.** A caller that adds a widget at runtime has to
be told **before** the write, in a way it can act on. And whisker must be correct
against an RV-9 older than that date too, because a whisker that only behaves on
a fixed one is a whisker that wedges somebody's board.

**`MAX_CONTOURS` used to fail quietly, and finding that out is what moved it.**
Measured 2026-10-02 (`tools/evidence/keyboard/`), when the cap was 16: a
`<path>` with more subpaths than that was **silently truncated**. No log line,
no dropped document, no error — the rest of the document drew normally around
the hole. The picture was a 36-key keyboard with twenty invisible keys and all
thirty-six labels, and the driver's own log line for it was `drew 1967 bytes in
3 ms`, a success. That is the worst shape a failure can take, and worse than
the `SRC_MAX` wedge it resembles in one specific way: it is **localised**, so
it reads as a bug in whichever widget happens to be missing.

RV-9's session **logged it and raised it** the same day, on the ground that
those answer different questions — the log is for the person whose picture came
out wrong, the cap is for the picture:

```
W rv9-svgwin: path truncated: 8 subpath(s) past 64, 0 point(s) past 256
              -- the rest of the document drew
```

**The cap is 64 now, and the way it got there is the part worth keeping.** The
contour buffer was a *local* in `do_path`, so the obvious way to raise it would
have raised the stack requirement of every program that writes to `/w0` —
whisker's included, and §5's note on the sink's stack cost explains why that
is a place whisker can least afford it. It sits in the device state instead, costing 512 bytes of the
window's own heap once. At four points a subpath `MAX_PTS` binds next, at 64
quads exactly.

So a 36-key keyboard as one path now fits, with 28 subpaths to spare, and
`tools/evidence/keyboard/` form C went from *broken* to the **cheapest of the
three** — 1,879 bytes against B's 1,960 and A's 3,361, drawing pixels identical
to A. But the rule this episode argues for is unchanged and is not "64 is
enough": **ask, and carry the answer**. A limit a program hopes to stay under
is not a limit, and whisker has now watched this number move once.
### 2.4 What RV-9's window does *not* do

Recorded as not done, in its own roadmap: font families and weights, rotated
text, arc x-axis-rotation, opacity, gradients, documents over 4 KB.

whisker must not require any of them. That rules out a good deal of ordinary
visual design — shadows, gradient fills, translucent overlays — and the honest
framing is that **whisker's look is flat because its substrate is**, not because
flat is fashionable.

**Nor does it decode entities, and that one reaches into the API.** `&lt;` draws
as the four characters `&`, `l`, `t`, `;` on the panel — measured. So text
**cannot be escaped**, only kept clean; and until 2026-09-30 a raw `<` in text
content hung the driver outright, inside `write`, holding the lock, on one core
(`review-2026-09-30.md` §3.3).

So **a label is restricted at whisker's boundary, not at its emitter**: ASCII
32..126, minus `<`, `&` and `>`. Bytes outside that range are the quiet version
of the same problem — they advance a cell and draw nothing. The refusal belongs
where the data arrives, because that is the only place that can say *which*
label was wrong. Note also that a document which **parses** as XML and one which
**draws** correctly are different documents the moment a `&` is in a label: the
escaped form is well-formed and wrong on the glass, the raw form is right on the
glass and not well-formed. Keeping such a label out is the only answer that is
both.

There is no `clipPath` either, so **text is not clipped to its widget**: an
overlong label runs out of its button and over its neighbour. whisker measures
and truncates, which §2.1 makes exact.

**What a flat substrate leaves for showing a state.** No shadow, no gradient,
no opacity — so a pressed button changes colour, and that is one signal doing
all the work. The panel is RGB565 and may be read at an angle, in sunlight, by
somebody who is not looking directly at it. So iteration 1 gives a widget a
second, geometric signal: **ticks driven inward from its four corners**, in the
label's ink, as one `<path>` of four two-point subpaths. **95 bytes**, drawn
only while the state is on — about 1.3 ms of C5 time against a 19 ms latency
budget. Shape and colour, rather than colour alone.

**Confirmed on the glass, 2026-09-30.** This was the one question a rendered
PPM could not answer, and Matthew watched `wflick` run on the board: the
pressed button reads well, ticks included. Worth keeping the arithmetic beside
the verdict, because it is what says the mark will survive the move to the P4:

| | C5 (1.47″, 247 PPI) | P4 (7″, 170 PPI) |
|---|---|---|
| tick length, 16 px | 1.64 mm — 9.4′ at arm's length | 2.40 mm — 13.7′ |
| tick stroke, 2 px | 0.21 mm — **1.2′** | 0.30 mm — 1.7′ |
| button height, 64 px | 6.6 mm | 9.6 mm |

20/20 acuity resolves about 1 arcmin, so 2 px is close to the floor on the C5
and reads anyway — which means it has margin on the bigger, coarser panel
rather than less. The 3 px stroke that was going to be suggested is not
needed.

The same table carries a separate warning that has nothing to do with marks:
a 64-row button is **6.6 mm** on the C5 against a ~10 mm fingertip. That panel
is not a touch target whatever is drawn on it. On the P4 the same 64 rows are
**9.6 mm**, right at the usual minimum — so widget heights in pixels want
checking against millimetres once, per panel, and 64 is the floor rather than
a comfortable choice.
### 2.5 What gBASIC already has (measured)

Source: `~/development/gbasic`, read 2026-09-29.

- **It already emits SVG with no dependencies at all**: `stdlib/chart.bas`,
  1,612 lines, **zero `load` statements**, deterministic output pinned byte-exact
  by `tests/run_chart.sh` and fed back through `xml.parse` for well-formedness.
  `stdlib/gpdf.bas` emits SVG too.
- **Its GTK surface is thin**: across the four `gi`-using libraries (`gtk`,
  `gtkui`, `sourceeditor`, `datagrid`) there are **21 distinct GTK types
  constructed and 70 `gi.*` call sites**. A renderer seam is a small job.
- **It has an unresolved question this answers**: `docs/gui_addressability_design.md`
  §0.3, *"which layer is the address space?"* — the declarative `gui` module has
  globally-unique validated ids but is GTK 3, experimental and unused; `gtkui` is
  alive and GTK 4 but its keys are sibling-scoped and it is GTK-specific by
  construction.
- **No SVG rasteriser is installed**: librsvg absent, no rsvg typelib. Pango is
  present (6 typelibs), so text metrics are reachable on a Linux host if needed.

**Superseded 2026-10-22: gBASIC removed GTK and is Qt-only** (gBASIC
`19a830f`; the last GTK commit is `d997c94`). Every GTK fact above, the `gi`
bridge, and both `gui` and `gtkui` are gone, and so is the addressability
question as it was put. What replaced them is a declarative **`window`**, read
by a backend, with `qt` the first (gBASIC `docs/qt_gui_design.md`). For
whisker that is a better seam than the one this section found: a second backend
is now a second reader of one declaration rather than a rival toolkit. Two
things from that design are worth carrying here, as facts about gBASIC rather
than arguments for whisker: Qt **cannot be statically linked** under LGPL-3, so
a gBASIC GUI program always needs an installed Qt, where gBASIC's releases
otherwise link statically to start on a bare machine; and the `chart.bas`
point above still stands. None of it is re-measured yet.

### 2.6 The input: none today, touch in October

**Revised 2026-09-29.** What follows about the *present* is measured and still
true; what it concluded about the future is superseded by a purchase.

**A Waveshare ESP32-P4-WIFI6-Touch-LCD-7B was ordered 2026-09-27 and arrives
7–20 October: 1024×600, five-point capacitive touch.** So the second function is
`hit(tree, x, y)` (D0, ratified). Five points are available; **whisker uses
one** — there is no gesture layer and whisker should not become one.

The C5 keeps `/gpio` and will probably never have touch, so a focus order must
stay *possible* without being built: give every widget a stable declaration
order and a traversal order exists, unimplemented, for free.

The rest of this section is the state of the C5 and remains accurate.

`components/rv9_io/src/` holds **14** driver files, and the target profile lists
15 drivers in all. **None of them is a touch driver.** (An earlier draft said 29;
the count was wrong, the conclusion was not.)
The panel is an **ST7789**, which is display-only; a touch panel needs a separate
controller (FT6236, CST816, GT911 or similar) and no driver for one exists. A
grep for touch across the whole tree returns only the English word.

Nor is there a local keyboard. RV-9's own design document, §on the terminal: *"a
USB keyboard cannot be attached to this board at any price... the terminal is the
only reason the shell has a keyboard at all."* Keyboard input arrives over UART
or SSH, from somewhere else.

**What does exist is `/gpio`**, where *"a pin opened for reading becomes an
input"*. So physical buttons are available today, and a touch panel is not.

Three consequences, and the third is the one that reaches into §4:

1. **§3's contract is half-real.** The output half *is* RV-9, exactly. The input
   half is **proposed and unbuilt**, and the earlier draft's claim that *"the
   touch controller is another device"* was false.
2. **whisker can still be built and fully tested**, because both its functions
   are pure and the host harness needs no hardware. But it cannot be *used* on
   RV-9 until some input device exists, and nothing here should pretend
   otherwise.
3. ~~**It is not yet known that the second function is `hit(tree, x, y)` at
   all.**~~ **Settled**: it is. See the top of this section and D0.

### 2.7 The P4 is a third surface, and it inverts one of these properties

whisker names two hosts and there are **three surfaces**. The P4 is not a bigger
C5 (`rv9-answers.md` §2.1):

| | C5 | P4 | Linux |
|---|---|---|---|
| panel | ST7789 over SPI, **holds its own framebuffer** | MIPI-DSI, **no framebuffer of its own** — the P4 scans it out of memory | whatever |
| who owns the pixels | the glass | **RV-9**, in 32 MB of stacked PSRAM (1.2 MB at 16bpp) | the toolkit |
| "untouched rows stay" | a property of the hardware | **RV-9's responsibility** | trivial |
| horizontal clip | not today (§2.2) | **straightforwardly possible** — the destination is memory RV-9 addresses | trivial |
| touch | none, `/gpio` only | 1024×600, five-point | every input you could want |

**Write the contract against the C5** — the constrained host must define it, and
that argument is still right. But do not bake *vertical only* into the widget
model, because the machine that will actually run a seven-inch touch interface
does not have that limit. §2.2's `rows` → `bounds` note is the concrete form of
this.

The P4 is also **dual-core** with **no radio of its own** (WiFi 6 arrives from a
companion ESP32-C6 over SDIO). Neither reaches whisker, which is pure — but they
are why the P4 is the *personal-computing* target and the C5 stays the real-time
one.

### 2.8 `/w0` is not the display system, it is *a* display system

Everything above measures RV-9's `drv_svgwin.c` on the C5's ST7789, because
that is the host that sets the budget and the only one that has been on a bench.
It would be easy to read this document as a description of what drawing *is*.
It is not. Counted honestly, whisker already faces more than one display system
and will face more:

| | what draws | what that changes |
|---|---|---|
| **RV-9 `/w0`, C5** | `drv_svgwin.c` → `raster.c` → ST7789 | the budget, and §5's stack note — the writer's own stack renders the document |
| **RV-9 `/w0`, P4** | same driver, MIPI-DSI, pixels in PSRAM | who owns the framebuffer, whether a horizontal clip exists, and every stack figure (§2.7) |
| **RV-9 `lcdcon`** | a text console on the **same panel** | not a whisker target — but it is why `/w0` is not privileged even inside RV-9. `panel.h`: *"shared by every driver that draws on it"* |
| **whisker's Linux host** | SDL2 over RV-9's own `raster.c` | the same pixels, with megabytes of stack and an allocator, so §5's trade is real and irrelevant at once |
| **gBASIC** | Qt, since 2026-10-22 (GTK removed) — a declarative `window` read by a backend, `qt` the first | a toolkit that renders on its own loop, where none of this arithmetic applies. A second backend to the same declaration is foreseeable; the GTK-era seam this row used to describe is gone (§2.5) |

**So the rule for this document, and for anything added to it: name the
substrate a finding came from.** A measurement on `/w0` is evidence about
`/w0`. It is evidence about *whisker* only where it shows whisker making a
choice it did not have to make — and the right response to such a finding is
usually to push the choice back out to the caller rather than to settle it
here. §5's note on what a sink costs in stack is the worked example: the
measurement is RV-9's, the conclusion binds RV-9's modules, and what whisker
takes from it is a reason to keep not deciding.

This is the same argument as §2.7's, one level up. §2.7 says *do not bake the
C5's limits into the model.* §2.8 says *do not bake `/w0` into it either.*

---

## 3. The substrate contract

whisker talks to a host through **two byte channels and nothing else**:

```
out:  a complete SVG document, plus the row range it needs repainted
in:   a point -- x, y, and whether it is a press or a release
```

Note what `out` does *not* say. It is never a fragment of XML and never a
drawing call: always a whole document, and separately a range of rows. That is
RV-9's mechanism exactly (§2.2), and it is the thing an earlier draft of this
document got wrong.

Note what `in` does *not* say: nothing about gestures, velocity, multiple
contacts or a stream. One point at a time, and the host decides what a sequence
of them means. The panel reports five and whisker uses one (§2.6).

**The `out` half is not an abstraction invented for portability — it is what
RV-9 already is.** `/w0` is a path you write to, plus a `RV9_SVG_SS_ROWS`
setstat for the row range (§2.2).

**The `in` half does not exist on the C5 and arrives in October on the P4**
(§2.6). A Linux host would satisfy both halves easily — a window, a rasteriser,
and a loop that reports clicks — which is precisely why the Linux host must not
be the one that defines them. Designing against the comfortable host is how a
layer arrives on the small target needing a mouse.

**Nothing has yet measured a tap end to end**, and whisker cannot fix that. When
the P4 arrives, the first measurement worth taking is finger-down to
pixel-changed: it includes an I²C touch controller, an interrupt, a process
wakeup and a repaint, and 38 ms is only the last of those. Budget for it in
iteration 2 rather than assuming the repaint figure is the whole story.

**Argued, not measured:** because the contract is bytes rather than a function
table, a host may sit at the far end of a pipe, a socket or a serial line. A
gBASIC program on a workstation driving a panel on an RV-9 board is the same
contract with a longer wire. That is worth *not* designing against, but it costs
nothing to leave possible.

---

## 4. Six decisions — all ratified 2026-09-29

These were named rather than assumed, because the gBASIC document this grew out
of was criticised for exactly that — it designed three chapters on top of a layer
choice it never asked about.

**All six are now ratified by Matthew**; `docs/decisions.md` is the ledger and is
the file to trust. The reasoning is kept below because a decision whose argument
is lost gets reopened, and two of the six were *changed* by the RV-9 review
rather than merely confirmed.

### 4.0 What is the input, and therefore what is the second function?

> **Ratified: `hit(tree, x, y)`.** Matthew, 2026-09-29, on the RV-9 session's
> answer — a 1024×600 five-point touch panel was bought on the 27th and arrives
> in October (§2.6). Not a judgement call in the end: the hardware settled it.

`hit(tree, x, y)` assumes **pointing**. The C5 has no pointing device (§2.6), and
what it does have is GPIO pins that can be read. So there were three futures and
they wanted different libraries:

| Input | Second function | Shape of the widget model |
|---|---|---|
| **A touch panel** (driver unwritten) | `hit(tree, x, y)` | pointing; no focus needed; any layout works |
| **GPIO buttons / a rotary encoder** | `focus_next(tree, from)` and `activate(tree, focused)` | **focus traversal**; a visible focus ring is mandatory; order matters more than position |
| **Both, or a remote terminal driving it** | both | the union, and a rule for which wins |

**This is not a detail to settle in iteration 2.** If the input is buttons, then
hit-testing is dead weight and the missing thing is a traversal order and a focus
indicator — a different library with a different test suite. Building the pointing
version first and discovering the hardware is a rotary encoder would mean
throwing away the half that took the work.

**Only the RV-9 side could answer it**, because it was a hardware question, and
the answer is the first row. The third row stays *possible* rather than built:
declaration order is a traversal order, so a focus model can be added to the C5
later without reshaping the widget tree.

**Iteration 1 is still the renderer alone** (§5) — not because the input is
unknown any more, but because `render` is the half that can be finished and
tested before a touch panel is on the desk.

### 4.1 What language?

| | For | Against |
|---|---|---|
| **C** | matches RV-9 exactly, builds as an ESP-IDF component, links into gBASIC as a native module; `raster.c` proves ESP-free C is achievable here | gBASIC gains a `HAVE_*` guard and a dependency |
| **Zig** | the house preference for systems work; exports a C ABI | adds a toolchain to an ESP32-C5 RISC-V build that currently needs none |
| **gBASIC** | zero toolchain, and `chart.bas` proves gBASIC writes SVG well | **cannot run on RV-9** — a tree-walking C interpreter does not fit a quarter megabyte, so the harder host would be unserved |

> **Ratified: C.** Matthew, 2026-09-29, departing from the house convention's
> preference for Zig with that departure made explicitly rather than by default.

RV-9 is the binding constraint and C is what it speaks. Zig's advantages are real
and are about *authoring*; the cost lands on the smaller target's build, which is
the one that can least afford it. Concretely, RV-9 modules are built by
`tools/build_modules.sh` with a specific riscv32 gcc, a linker script that
**asserts `.data` and `.bss` are empty**, and a build step that then **proves**
position independence by linking every module twice at different base addresses
and comparing the bytes. Teaching Zig to satisfy all of that is achievable and is
a project of its own, before whisker's first line.

#### The module rules are a constraint on the code, not just on the build

**This is the thing most likely to cost an iteration, and the review never asked
about it** (`rv9-answers.md` §2.5). A program on RV-9 *is* a module, so anything
a module links inherits every rule a module obeys:

- no `.data`, no `.bss` — the link **fails**, which is the good case
- no libc: no `memcpy`, no `malloc`, no `printf`
- **no 64-bit division** — `uint64_t / n` calls `__udivdi3` in libgcc, not linked
- **no `static const` array of pointers**, and no `switch` over string literals:
  both compile to a table of absolute addresses and break position
  independence. **Plain `static const` *data* is fine** — a byte table, a
  string blob with integer offsets, a struct array of inline `char[N]`. It is
  addresses in rodata that break this, not constants. (True since 2026-09-30:
  modules used to link at base 0, where the linker relaxed the PC-relative
  pair into an absolute load and *any* named `static const` object failed. See
  `rv9-answers.md` §7.)
- no local array initialised from a string literal — `char pre[] = "btn";`
  becomes a `memcpy` from rodata

**A widget dispatch table is the natural design for this library and is exactly
what that build refuses.** So is `static const char *kinds[] = {...}`. But a
`static const w_t TREE[] = {...}` with inline `char[N]` labels, or with
integer offsets into a string blob, **does** link — both measured. A widget
tree may be static data; it may not be a table of pointers. RV-9 hit
this twice; the second time a working module needed rewriting, and `have` now
walks a space-separated string with a helper instead of indexing an array of
`const char *` — the array version was correct C, read better, and was not
position independent.

**Build shape: header-only C, like RV-9's `modlib.h`.** Each module links its own
copy, there is no module ABI to satisfy, it compiles unchanged in
`tools/hosttest`, and it links into gBASIC as a native module. `RV9_MOD_LIBRARY`
exists as a module *type* but nothing links against libraries yet, so a
shared-library whisker would be building that mechanism first. If whisker later
wants to be a **component** — part of the firmware — RV-9 would want it behind a
path rather than a linked API, which is a different conversation.

### 4.2 One implementation, or a specification and two?

The alternative to a shared C core is a written specification plus a corpus of
`tree → expected SVG` and `point → expected id` fixtures, implemented twice —
once in C for RV-9, once in gBASIC for gBASIC.

It is genuinely tempting, because a gBASIC implementation would need no native
module, no build integration and no guard, and `chart.bas` shows it would be
pleasant to write.

> **Ratified: one implementation.** Matthew, 2026-09-29.

Two representations of one declaration drift; gBASIC's own test suite has tripwires against exactly this shape in four
places. A shared corpus makes the drift *visible* but does not stop it, and the
failure would be a widget that is hit-tested in one place and drawn in another.

### 4.3 How much layout, given that a box model is refused?

RV-9 refused CSS partly to avoid a box model, and a widget set needs *some* way
to say "these three buttons, in a row, filling the width."

> **Ratified: a single-axis stack, row *or* column.** Matthew, 2026-09-29, on the
> RV-9 session's measurement. This is the one recommendation the review
> **changed**: the original said column-preferred and priced a row as something
> to avoid.

**The smallest thing that is not nothing:** a single-axis stack (row or column)
with a per-child weight, and padding as one number. No grid, no flex-wrap, no
min/max, no baseline alignment. That is enough for a control panel and not enough
for a document, which matches what the substrate is for.

**This is the decision most likely to be got wrong by being generous.** Every
layout feature is paid for twice — once in the 4 KB output ceiling, once in the
38 ms repaint budget.

**An earlier draft of this section over-priced the row, and §2.2 now has the
measurement.** A row costs **1.77× a column at 320×172 and 1.55× at 1024×600**,
both a fraction of a frame — roughly 7 ms against 12 ms on the C5, against a
38 ms budget. The price is paid in *document bytes*, because siblings sharing
rows must all appear in the repaint, and not in bands.

So: **allow a row. Allow a 2×2 grid when it comes** — it is what a seven-inch
touch panel will want, and it is affordable. What to keep refusing is **deep
nesting**, where every cell shares rows with its whole row and columns with its
whole column and the byte cost compounds. Prefer a column where it is the natural
shape, not where it has to be contorted into one.

### 4.4 Is the address space the SVG `id`?

> **Ratified: yes.** Matthew, 2026-09-29.

This is the decision with a consequence outside whisker.
An SVG `id` is document-unique by the XML specification. So is a declarative
`gui` widget id in gBASIC — globally unique per window, validated, flat
(`win.cancel` resolves, `win.row.cancel` does not; measured 2026-09-29).

They are **the same rule**. Adopting SVG `id` as whisker's address space means
gBASIC's §0.3 tension resolves rather than being traded off: the identity rules
it should pick are the ones its eventual backend already enforces, and `#id` /
XPath is a path grammar that exists and is standardised.

### 4.5 Who retains the tree?

RV-9 deliberately retains **nothing** — the SVG text is the display list. But
`hit(tree, x, y)` needs a tree, and something has to hold it between a draw and a
tap.

> **Ratified: the caller holds it; whisker is pure.** Matthew, 2026-09-29.

The host already holds the SVG
text; the application already holds its own state. A retained tree inside whisker
would be a third copy that can disagree with both. The cost is that the caller
passes the tree to every call, which on RV-9 is a pointer and in gBASIC is a
record — and gBASIC records are values, so this is the grain of both hosts rather
than a compromise.

---

## 5. Iteration 1 — the renderer alone

Per house methodology: the first iteration is a working product, not scaffolding.
`render` is the half that can be finished and tested before a touch panel is on
the desk, and it is unaffected by anything `hit` will need.

**Scope:** labels and buttons in a single-axis stack, **column or row** (D3).
Header-only C (D1). The caller owns the tree (D5); the SVG `id` is the address
space (D4).

```
render(tree, sink, ctx)            -> a complete SVG document
render_clipped(tree, ids, n, sink, ctx)
                                   -> a complete document, same viewBox,
                                      containing only what intersects those
                                      widgets' rows, backing included
rows(tree, ids, n, device_h)       -> the device row range for RV9_SVG_SS_ROWS
```

**Why a sink rather than a returned string.** `render(tree) -> text` implies a
4 KB buffer, in a program budget of roughly 39 KB, with no allocator in
`rv9_mod_env_t` and modules typically declaring 1.5–3 KB of stack. A sink costs
nothing, keeps the buffer form for tests — a sink that appends to an array *is*
the buffer form — lets §2.3's byte budget be enforced **during** emission rather
than discovered after it, and is position-independent, because a function
pointer *passed* is fine and only a stored table of them is not.

**Note the set form.** `rows(tree, id)` taking one id cannot be retrofitted
cheaply, because by then callers have written loops. A real interface changes
more than one widget at a time — a value updates while a button is held — and two
widgets in different bands mean either two clipped writes or one clip spanning
both. The set form lets whisker make that choice; the single form makes the
caller make it badly. (`rv9-answers.md` §3.3.)

`rows` returns **device rows**, not viewBox units (§2.2), so it needs the device
height. Take it as a parameter rather than reading a device: whisker stays pure,
and the host got it from `getstat(RV9_GS_SIZE)` on `/w0`.

#### Justify — where the leftover space goes

**Built 2026-10-04**, the first thing taken from `scale-sketch.md` and the only
one; the rest of that sketch stays unratified. It is an extension of **D3**
rather than a new decision: D3 settled a single-axis stack with a per-child
weight, and this settles what happens to the surplus when **no child claims
it**.

```
WSK_START    all of it after the last child   (the default, and what
WSK_END      all of it before the first        whisker did before)
WSK_CENTER   half at each end
WSK_BETWEEN  shared between the children, none at the ends
WSK_AROUND   shared around them, half-shares at the ends
```

**`weight` and `justify` do not compete**, and that is the one interaction
worth stating: a stack with any weighted child has *no surplus left*, because
the children took it, so a justify has nothing to place and does nothing. That
is asserted with a control rather than left to be discovered.

**The arithmetic is computed from the index, not accumulated**, so rounding
cannot drift: `free * i / (n-1)` is exactly `free` at the last child whatever
the division threw away on the way — the same care the weighted path already
took by giving the last weighted child the remainder. Asserted: under
`WSK_BETWEEN` the gaps it makes are *equal*, and the last child ends exactly on
the far padding.

**What it cost, measured rather than guessed.** This document twice called it
"free" and "zero extra bytes" before it was built, and neither was quite right:

- **~96 bytes of code** per module — `module_shape.c` went 3,972 → 4,068.
- **+1 byte** in the document for the panel measured, and that is coordinate
  digits, not markup. The assertion that holds is the one worth making:
  **justify adds no elements**, it only moves them, which the suite checks by
  counting `<rect>` and `<text>` under two justifies.

`WSK_START` is zero, so an unset tree lays out byte for byte as it always did —
every golden in the suite is unmoved.

#### "A sink costs nothing" is wrong on one host, and the fix is the caller's

**First, whose problem this is.** What follows is true of RV-9's `/w0` and of
nothing else whisker has met. It is in this document because `/w0` sets the
budget (§2), not because it is a property of writing SVG — and the conclusion
it argues for is that whisker should keep **not deciding**, which is the only
conclusion that survives contact with a second display system. §2.8 is the
general form.

That done: on `/w0`, "a sink costs nothing" is true about *memory* and false
about *stack*, and the difference was found on 2026-10-02 by RV-9's session
bisecting two stack declarations for whisker programs that were both wrong —
one of which overflowed on the board.

**Drawing to `/w0` renders on the writer's stack.** RV-9's `modules/pic`
already recorded it. whisker streams rather than buffers, so the `put()` that
finishes a document runs RV-9's entire rasteriser **with every one of
whisker's layout frames still live beneath it**. The two depths add. That is a
real consequence of the choice above, and the trade is sharper than "a sink
costs nothing": the 4 KB buffer is saved and paid for in stack, at the worst
possible moment.

RV-9 asked the obvious follow-up — a buffering sink would pay the two depths
separately and could declare a smaller stack — and left it as *"worth a
measurement rather than a decision."* `tools/evidence/stack/` is that
measurement, from `-fstack-usage` frames and the call graph in the object file,
with tail calls separated from calls because `-Os` emits plenty of both:

| whisker's chain, down to the write | |
|---|---|
| `module_shape.c` — one stack | 560 bytes |
| `module_input.c` — a field | 576 bytes |
| `module_compose.c` — a composite | 800 bytes |

Call the rasteriser's own depth **R**. It is beneath the module either way, so
it cancels, and the comparison is clean — `buffered.c` is `module_compose.c`
with the sink changed and nothing else:

| | stack | statics |
|---|---|---|
| **streaming** | 800 + R | 0 |
| **buffering** | 544 + R | 4,096 |

**Buffering saves 256 bytes of stack and spends 4,096 of statics**, and both
come out of one process footprint — `rv9/module.h`: *"its own stack, statics
and descriptor"*. It is a bad trade by 3,840 bytes whatever R turns out to be.

*Remeasured 2026-11-11, after §5f made drawing recursive:* one stack 640,
a composite 960, each level of nesting 256 more; buffering now saves 400 and
is a bad trade by 3,696. The conclusion did not move.
Note where the buffer would have to live: not a local array, which is the
stack this was meant to save, and not `.bss`, which a module does not have —
only `env->statics`, declared in `build.conf`, which at least makes the cost
visible rather than discovered by an overflow.

**So an RV-9 module should not buffer, and that is now measured rather than
assumed.** The saving is small because whisker's own chain is small; streaming
puts that chain beneath the rasteriser, it does not pay for the rasteriser
twice.

**But note what that sentence does *not* say.** It is a finding about RV-9's
modules, not about whisker's API, and the two were never the same question.
whisker emits through a sink precisely so that **buffering is the caller's
choice**: a sink that appends to an array *is* the buffer form, as this section
said four paragraphs above it was written. A host that would rather hold the
document — one with an allocator, a stack measured in megabytes, or a renderer
that runs later on its own thread — passes a buffering sink and whisker never
knows. What the measurement settles is which sink an RV-9 *module* should pass.
Had it come out the other way it would still have settled only that.

**What R actually depends on — answered 2026-10-03, by being wrong about it.**
`wstat` was staged with a declared stack of 8,192, reasoned from its call graph
plus `wflick`'s board figure: *"a minimum somewhere near 6,432"*. RV-9 bisected
it. **It runs at 5,120**, and is declared at 6,144 — *less* than `wflick`'s
7,168, despite `wstat` having the **deeper module chain** of the two (880 bytes
against 592).

The reason is the one that matters:

> **The renderer's depth depends on what the DOCUMENT contains, not on the
> program.** `wflick` draws corner marks, so it reaches `do_path` and
> `rv9_raster_fill_n` — a **624-byte frame** on its own. `wstat`'s readout has
> no paths in it at all.

So the rule, and it is not the obvious one: **measure the stack with the
richest document the program can emit**, not with a typical one or with
another program's. A figure measured against one document does not transfer to
another even on the same board.

**And whisker's case is unusually clean.** `<path>` appears **exactly once** in
`whisker.h` — in `wsk__marks`. Corner marks are the only path whisker can
emit; everything else is `<rect>`, `<text>` and `<g>`. Two consequences:

- A program that never sets `WSK_MARK_CORNERS` never reaches the path
  renderer, and the measured difference between the two board figures is
  **about a kilobyte of declared stack**.
- **`-DWSK_NO_MARKS` makes that a guarantee rather than a habit** (§7). A build
  without marks *cannot* emit a path, so its lower stack requirement is a
  property of the binary rather than of the document it happens to produce
  today. That is a much better argument for the minimal profile than the 288
  bytes of code it was sold on — **stack is the scarcer thing**, and this buys
  roughly four times as much of it as the code saving.

**What is still not whisker's, and is worth knowing before writing anything
that draws:** R itself. `pic`'s figure of 2,080 bytes is the only one written down
anywhere, so it is the one a whisker program would reach for, and it is **not
an upper bound**. Against RV-9's board bisections, a whisker document costs the
rasteriser **at least 4,528 bytes** — more than twice that — and R differs by
**at least 1,232 bytes** between `wflick`'s document and `wcompose`'s. There is
therefore no single number for "drawing to `/w0`" and a program cannot be given
one. What a whisker program *can* be given is its own chain, which is what
`tools/evidence/stack/` prints — and that part *is* host-neutral, because it is
measured from whisker's own frames and nothing else. The rest has to be
bisected on the hardware, and on the P4 — 75 bands against 22, and RV-9 owning
the pixels in PSRAM rather than the panel holding them (§2.7) — bisected again
rather than carried over.

**Done means:**

1. `render(tree)` output parses, and a realistic panel of a dozen controls fits
   **under the 4 KB `SRC_MAX` ceiling** — asserted, because the ceiling is real
   and is re-paid per band (§2.2, §2.3).
2. `render(tree, ids, n)` and `rows(tree, ids, n)` agree: everything the document
   draws lies inside the reported rows, and every widget intersecting those rows
   is in the document. **With the control** that a widget *not* intersecting them
   is absent — without it, "the clipped document is correct" is satisfied by
   emitting the whole scene every time, which is the thing being optimised away.
3. **The band is cleared to the device background, not the scene's** (§2.2), so a
   clipped document over a coloured panel must carry its own backing. Asserted by
   rendering over a non-default `OPT_BG` and requiring the backing to be present.
   **This is not hypothetical**: RV-9's `flick` failed exactly this and shipped
   two black strips for months, because no geometric check sees it.
   Assert too that the backing covers **the rows and not the screen**, and that
   the rows are the **snapped** ones: asserted at a widget that is *not*
   8-aligned, because an aligned one passes without exercising the rule
   (`review-2026-09-30.md` §3.4).
4. Widget heights **land on multiples of 8** where the caller does not say
   otherwise, since the clip snaps outward to 8-row bands and a straddling widget
   costs a whole extra band for nothing (§2.2). **The default button is 64
   rows** — eight bands, band-aligned, and about 9 mm on the P4's ~170 dpi,
   which is a finger. That number comes from the panel a person will touch, not
   from the C5's proportions.

   **Checked against a finger, 2026-10-01, rather than left as arithmetic.**
   48, 64 and 80 rows were drawn at matched *physical* size on a 102 dpi
   monitor — 7.2, 9.6 and 12.0 mm, which is 29, 39 and 48 pixels there — and
   judged by touching them. **64 was the comfortable one**, so the default
   stands, on evidence rather than on a calculation.
   `tools/evidence/finger_size` is the card, and will redraw it for any target
   size on any screen. The pressed state was drawn too, so the corner marks
   were seen at the 2.4 mm they will really be.

   What that does **not** settle is touch *slop* (§5b), which needs a real
   capacitive surface and is still open — and it is one person's finger on a
   surrogate screen, which is worth more than arithmetic and less than the
   panel itself.
5. `render` **refuses** a document it cannot fit in the caller's byte budget,
   and says so before writing anything, rather than emitting a prefix (§2.3).
   Asserted with the control that a panel one widget smaller is accepted.
6. `render` **refuses a label** carrying `<`, `&`, `>` or a byte outside
   32..126, naming the widget (§2.4). Control: the same label, legal, is drawn.
7. It **compiles under RV-9's module rules** (§4.1), which is a test and not a
   build detail: build the iteration-1 source with `tools/build_modules.sh`'s
   flags and linker script, and let the double-link position-independence check
   run. A widget table that works on the host and is not position independent is
   the expected failure, and it should fail loudly in iteration 1 rather than
   quietly in iteration 3.
8. Rendered through RV-9's own `tools/hosttest/render.c` to a PPM **that a person
   looks at once** — because *"a picture can be geometrically perfect and still be
   wrong in a way only an eye catches"*, which is RV-9's own lesson, learned from
   circles that came out lumpy with the right radius and the right area, and
   re-learned by the `flick` strips.

**Sizing rule, and it is what makes the layer scale:** widgets are sized in
**pixels, not proportions**. A repaint costs *(its bands ÷ total bands)* of a
frame, so a fixed-height widget costs about the same in absolute terms on a large
screen as on a small one, while a proportionally-scaled one costs a constant
*fraction* and therefore gets absolutely slower as the screen grows. A 48-row
button is 6 bands at 320×172 and 6 bands at 1024×600; grown to keep its
proportion it is 21. **Let a bigger screen hold more widgets rather than bigger
ones** — which is also what touch wants, since a target should be about a finger
wide whatever the panel. (`rv9-answers.md` §4.)

**The device and the area are two different numbers, and conflating them is
the wrong-strip bug.** A tree carries the device size, which is the viewBox and
must stay the viewBox: user units are then device rows and `rows` needs no
conversion. Where the stack *sits* inside that is a separate rectangle,
`wsk_area`, the whole device until it is narrowed. A toolbar across the top of
a 172-row panel is an area of 84 rows, not a device of 84 rows — the second
scales the document onto the glass and every row number in it becomes a lie.
Found by drawing one and looking at it: the pressed button's lower two corner
marks were outside the clip and simply absent, which no geometric check saw.
It was also meant to be how a grid arrives later — two stacks as two trees over
one device, each with its own area — and **that part is not true as built**
(`gbasic-gap.md` §4): a full render paints its backing across the whole device,
so the second tree erases the first. `wsk_area` bounds where a stack lays out,
which is what fixed the toolbar; making two trees *compose* needs a tree that
paints no background, and then an answer for whose backing a clipped repaint
carries. That belongs to whichever iteration wants a grid.

A widget also carries a **mark** — `WSK_MARK_CORNERS` today — which is how a
pressed state is shown without the shadows and gradients §2.4 rules out. It is
the caller's to set, because whisker holds no state: a press is something the
host knows and the tree records, like the fill beside it.

**And the half of the sizing rule that was missing.** The rule above is about
the extent *along* the axis. Across it, a column simply took the whole area —
which at 1024 wide is a **1016×64 button, sixteen to one**, a letterbox no
finger is shaped like. Found by rendering the same tree at the P4's size and
looking at it, which is the first time whisker's own output had been seen
anywhere but the C5. So a tree carries a **cross-axis cap**: the widget is held
to it and centred in what is left, and a cap wider than the panel does nothing
at all — so one tree is sensible on both boards without every caller doing the
arithmetic from the device size it has just read. That is §2.7's instruction
not to bake the C5's limits into the model, pointing the other way for once.

**Explicitly not in iteration 1:** `hit` (iteration 2), the gBASIC binding,
focus, keyboard, scrolling, text entry, a grid, nesting.

**What iteration 1 proves, stated plainly:** that a widget set can be described,
drawn, and repainted a band at a time within RV-9's budgets, in code that a
module can legally link. It proves nothing about interaction, and until the P4
arrives nothing here can.

## 5b. Iteration 2 — `hit`, built before the panel arrives

**Scope:** `wsk_hit(tree, x, y)` → the widget at that point, or nothing. One
point; the panel reports five and whisker uses one (§2.6). No gestures, no
velocity, no stream — the host decides what a sequence of points means.

The point is in **device pixels**, which costs nothing because the viewBox is
the device (§5): a tap arrives in the same units `rows` returns.

**Why now rather than in October.** §5 deferred this because `render` was the
half that could be finished without a panel on the desk. That was true and is
not the whole argument: §1 says *both* functions are testable with no hardware
— a point in, a name out — and the real gate was D0, which is settled. What
will actually be scarce when the board arrives is **board time**, so the hit
test is better written now and the panel spent on the measurement nobody has
taken.

**Done means:**

1. For **every** widget, a point at its centre and at each of its corners
   returns that widget.
2. **It returns nothing in the gaps, nothing in the padding, and nothing
   outside the area.** This is the criterion the others are worthless without:
   *"`hit` returning an id is satisfied by 'always return the first widget'
   unless a point in the gaps is asserted to return nothing"* — the house
   evidence standard, written for exactly this function.
3. Edges are **half-open**, so two widgets with no gap between them never both
   claim the pixel they share, and no pixel between them belongs to neither.
4. **The loop closes**: a point becomes an id, the id becomes a row range, and
   the clipped document repaints that widget and no other. Asserted end to end
   through RV-9's rasteriser, at the pixels, because that is the whole of what
   an interaction is.
5. It compiles under the module rules and is position independent, as in §5.
6. The same tree hits correctly at both panel sizes and under a cross-axis cap,
   since the cap moves every widget sideways and a hit test that ignored it
   would be wrong only on the board that has touch.

**Explicitly not in iteration 2:** a focus model, gestures, multiple contacts,
and **touch slop** — the question of whether a tap two pixels into a gap should
count. That one is deliberately left open, because the right tolerance depends
on how accurate the controller's centroid actually is, and nobody has measured
it. Exact rectangles today, and a number after the board says what it needs.

**Measured on the P4, 2026-10-24** (`wslop`, `tools/evidence/slop/`). One
finger, five marks, eight taps each. **Scatter about the mean is 7–17 px rms
and 12–26 px worst — 1.7 to 3.8 mm**, the worst in the corner furthest from
the hand. **Drift between DOWN and UP was zero on every one of 40 taps**, so a
press and its release belong to the same widget. Against the default 64 px
target that is comfortable: a tap aimed at the centre lands inside it with
room to spare, and one in a 4–8 px gap is a near miss, not a choice.

**Bias, measured properly the same afternoon (run 4, sized marks): at most
10 px (1.5 mm), and nil at the corners**; scatter 9–21 px worst, drift zero
again. So **`hit` stays exact**: the touch lands where the finger aims to
within its own scatter, and the scatter turns into a layout rule rather than
a tolerance — a widget meant to be tapped wants to be at least twice the
worst scatter, about 42 rows, which the default 64 clears. A tap in a 4–8 px
gap is an aim at an edge, and nothing a hit test should guess at.

What follows is the account of the run before it, kept because it is how
the layout bug behind D10 was found.

**Bias was not measured, and the first account of it was wrong.** Every tap
landed +37 to +48 rows low, and I reported it to RV-9 as the panel drawing
~45 rows low. It was whisker's: the marks were buttons with `size = 0`, which
in a column take `WSK_BTN_ROWS` (64) whatever their area says and overflow
it downwards — so each "mark" was a 12×64 bar hanging below its target, and
the 4-row edge bar meant to check the panel was a centimetre thick
(`rv9-answers-2026-10-24.md`). The scatter stands, since a constant offset
drops out of a spread, with two qualifications: it is the spread of aims at
the middle of a tall bar rather than at a point, and the bottom two marks ran
off the glass, which squeezed their taps. A re-run with sized marks is what
measures bias, and is owed.

That re-run is the paragraph above.

**And the measurement nobody has taken**: finger-down to pixel-changed, end to
end. That number includes an I²C controller, an interrupt, a process wakeup and
a repaint, and the 19 ms of §2.2 is only the last of those. It is the first
thing to do when the panel is on the desk, and it needs an RV-9 touch driver,
which does not exist yet (§2.6).

## 5c. Iteration 3 — composition, because the keyboard asked for it

**Scope:** more than one stack over one device, in one document. Nothing else:
no nesting, no box model, no second axis inside a stack.

**Why this and not another widget.** §6's measurement (`gbasic-gap.md`) says the
distance to gBASIC's declarative `gui` is one widget, `input`, and that on RV-9
an input field means an on-screen keyboard. Drawing one is what found the defect
below. So this iteration is not a widget at all — it is the thing the only
remaining widget needs, and it was discovered by trying to build that widget
rather than by deciding what ought to come next.

**The defect, stated plainly.** §5 promised a grid as *"two stacks are two trees
over one device, each with its own area"*. It does not work: `wsk_render` emits a
backing rect across the whole device, so the second tree erases the first. Four
keyboard rows came out as one. A picture showed it at once and no assertion would
have — the geometry of every row was right.

**The answer, and it is one sentence: the background belongs to the document,
never to a stack.** That is the question §5 left open — *whose backing does a
clipped repaint carry* — and it dissolves once the document is a thing with a
name. The document owns the device size, the background, and the rows being
painted. A stack contributes widgets and no background at all. A clipped repaint
is then a document over the band's rows that offers itself to every stack in
turn, and each contributes only what intersects: the band comes out complete
whichever stack the tapped widget was in, and no stack has to know another
exists.

**Shape.** The emitter splits where it already had a seam:

```
wsk_open(doc, sink)        <svg>, the backing for doc's rows, the shared <g>
wsk_part(doc, tree, sink)  that stack's widgets, clipped to doc's rows
wsk_shut(sink)             </g></svg>
```

`wsk_render` becomes exactly `open` + `part` + `shut`, so the single-stack path
and the composite path **are** the same code and cannot drift — D2's reason,
applied to the emitter rather than to the two functions.

The two-pass refusal survives: `wsk_compose(body, ctx, sink, budget)` runs the
caller's body once against a counting sink and once for real, so a composite
over `SRC_MAX` is refused before a byte, as §5's criterion 5 demands of a single
tree. The body is a function pointer **in a parameter**, which is already how
the sink works and is position independent; it is a stored *table* of them the
module rules forbid (§4.1). The body must emit the same bytes twice — it is
called twice — which is a real constraint on the caller and is why it takes a
`ctx` rather than closing over anything.

A stack with its own `font` or `ink` gets a nested `<g>`; one that matches the
document's gets nothing, so the common case costs zero bytes.

**Done means:**

1. Two stacks over one device **both appear, at the pixels**, through RV-9's
   rasteriser, in a picture a person looks at. The control is the same two
   rendered the old way, where the second is asserted to have erased the first —
   without it this criterion is satisfied by a harness that drew one stack.
2. A **banded** repaint of a widget in one stack carries the other stack's
   widgets that intersect that band, and the control is a band intersecting
   nothing of the second stack, which must not carry it.
3. It **refuses** over budget before writing a byte, like §5's criterion 5, and
   the control is a composite one widget smaller being accepted.
4. A stack whose device differs from the document's is **refused**
   (`WSK_E_DEVICE`) rather than laid out against the wrong size. That is the
   wrong-strip bug's family (§5) and the one mistake this API newly makes
   possible.
5. **Byte-exact against the existing goldens.** The refactor is supposed to move
   nothing, and the whole §5 and §5b suite re-run is the assertion that it did
   not.
6. Module rules and the double-link, as §5 criterion 7.
7. **Measured, not assumed: what composition costs or saves.** Four keyboard
   rows as four documents pay four framings; as one composite they pay one. The
   number goes in the gap document beside the 3,848 it corrects.

**What this does not fix.** Not the keyboard's bytes — 36 keys were 94 % of
`SRC_MAX` and one framing back is a few per cent, not an order. Composition is
the structural half; the byte half is still the three options in
`gbasic-gap.md` §3, and still nobody's to decide today.

**Explicitly not in iteration 3:** nesting a stack in a stack, a real grid
layout that computes cells (the caller places areas), focus, scrolling, and
`input` itself.

### What it came to, 2026-10-02

Built, and all eight criteria met. 106 checks where §5 and §5b left 74.

**The measurement turned out to be the point.** 36 keys at 1024×600:

| | bytes |
|---|---|
| as four documents, one per row | **4,186** — and they erase each other |
| as one composite | **3,775**, 321 under `SRC_MAX` |
| the three framings composition drops | **411** |

411 is larger than 321. So a 36-key keyboard **does not fit without
composing** — this is a correctness iteration twice over, once in what
reaches the glass and once in what fits the ceiling. The 3,848 in
`gbasic-gap.md` was the same keyboard measured before it had ids and a TAB
key; the shape of the conclusion is unchanged and the number is now the
measured one.

**And a control that was not a control.** Criterion 6 asks whether the
function pointer `wsk_compose` takes links in a module. With one body, gcc
const-propagated it: `jal comp_body` inside `wsk_compose.constprop.0`, no
address ever materialised, and the double-link proved **nothing at all** about
the construct the criterion exists for — while passing. Found by disassembling
the module rather than by trusting that it had been tested. `module_compose.c`
now chooses between two bodies on a number only the window knows, which forces
`auipc`/`addi` into a register and an indirect call, and *that* is what the two
link bases now compare. The house rule about controls turns out to apply to
builds as well as to assertions.

**One thing seen in the pictures and deliberately not fixed:** a stack does not
clamp to its area. Two 64-row buttons in a 112-row area simply run off the
bottom of the panel. That is true of iteration 1 and is not composition's to
change; it is noted here so it is a known behaviour rather than a surprise, and
the pictures set sizes that fit.

**Changed 2026-10-24 (D10): such a stack is now refused**, with `WSK_E_FIT`
naming the widget that crosses the end. "Known rather than a surprise" held
for the pictures and not for the next program written — `wslop`'s marks were
exactly this and cost a day on the P4. Turning the check on found that
`module_compose.c` itself had been doing it on the C5 all along: the pictures
sized their buttons to 47, the module never did, and `wcompose` drew Cancel
28 rows off the panel. It sizes them now, on short screens only.

---

## 5d. Iteration 4 — `input`, which is the last widget

**Scope:** a text field. One widget kind, `WSK_FIELD`: a trough, its text, and
a caret where the next character goes. Nothing else — no selection, no cursor
keys, no scrolling by drag, no clipboard.

**Why it is the last one.** §6's measurement says gBASIC's declarative `gui`
accepts three component kinds, whisker had two, and the third is this. Nothing
after it has a caller at all (`gbasic-gap.md`). That is the whole argument for
building it and the whole argument for stopping afterwards.

**Two decisions arrived before it did.** **D6**: `input` goes only to hosts with
an input device, so the C5 is out — not on bytes, which turned out to be half
the budget rather than 94 % of it, but because the C5 has nothing to press a key
with and a key on its panel is 4 mm against the 9 mm a finger wants. **D7**: the
mouse stands in for touch until October. A click is one point, which is exactly
what `hit` takes and exactly what the panel will deliver, so the loop — point,
name, band, repaint — can be finished and watched now.

**What whisker supplies and what it does not.** whisker is pure (D5), so it
holds no text. The field's characters live in the widget the *caller* owns, and
the caller appends to them: whisker says which key was hit and draws what the
caller put there. There is no key-to-character map in here, because a layout is
an application's business and a shifted layout is just a different set of
labels. The on-screen keyboard is not a new widget either — it is button stacks
and §5c, which is why §5c came first.

**Three things a field does that a label does not**, and each is a real
difference rather than a style:

1. **It is left-aligned.** A label is centred by the document's `<g>`; a field
   spells `text-anchor="start"`, because text being typed must not move under
   the finger as it grows.
2. **It shows the tail, not the head.** A label truncates what overflows; a
   field that did would hide what you just typed. The last characters that fit
   are the visible ones.
3. **It carries a caret, and only when told to.** `WSK_MARK_CARET` beside
   `WSK_MARK_CORNERS` — the caller's to set, like the pressed fill, because
   focus is state and whisker has none.

**Done means:**

1. The text is **left-aligned in the trough** and the caret sits where the next
   character will land — asserted at the pixels, not only in the document.
2. Text longer than the field shows its **tail**, and the caret stays inside
   the trough. Control: a string that fits is not scrolled, and the two cases
   are both asserted to occur.
3. The caret is drawn **only when marked**. Control: the same field unmarked
   has none, checked at the pixels — a caret is two columns and an assertion
   on the document would pass on a caret drawn in the wrong place.
4. **The loop closes with a real pointing device.** On `host/linux`, clicking a
   key appends a character and repaints **only the field's band**: pixels
   inside it change, none outside. That is D7 being spent on something.
5. A **field and a full keyboard together fit `SRC_MAX`** at 1024×600, measured
   and recorded — and if they do not, that is the finding and the compact form
   in `tools/evidence/keyboard/` is what it buys.
6. Module rules and the double-link, as §5 criterion 7.
7. A person looks at it, as §5 criterion 8.

**Explicitly not in iteration 4:** a key-to-character map, shift state, a
cursor that moves, selection, multi-line text, scrolling, password masking, and
any notion of focus beyond the caller setting a mark.

### What it came to, 2026-10-02

Built, all seven criteria met. **135 checks** in the suite and **19** on the
host, where §5c left 106 and 12.

**The loop closes, and it closed with a mouse.** `host/linux/selftest.c` pushes
a click on a key, `wsk_hit` names it, the application copies that key's own
label into the field, and the repaint that follows changes **83 pixels, all of
them inside the field's four bands** — nothing outside, asserted with a control.
`./run.sh --input` is the same loop with a person in it.

**It all fits, and barely.** A field and 36 keys at 1024×600 compose to **3,981
bytes, 115 under `SRC_MAX`**. That is enough to be true and not enough to build
on: a panel behind the keyboard, a second field, or a title would not fit. The
compact form in `tools/evidence/keyboard/` is worth 1,746 bytes and is what
buys the room, when something needs it.

**A field holds 31 characters and a NUL**, because that is `WSK_TEXT_MAX`. Found
by writing the tail-scroll test and discovering it could not scroll: a 308-wide
field at font 16 holds **36** characters, so it outruns the buffer before it
outruns the trough. The tail matters at touch-sized fonts and in narrow fields,
which is where a field on a panel actually lives — at font 24 the same field
holds 24, and the test exercises it there. Raising the cap is one line and costs
every widget in RAM; nothing needs it yet, and a field that silently stopped
accepting characters would be worse than one that says 31.

**What a person sees**, and it is the check two of these criteria needed: the
text is hard left in the trough, the caret sits immediately after the last
character, the leading characters have scrolled off, and the trough reads as a
well rather than as a button beside the one next to it.

---

## 5e. Iteration 5 — scrolling, because the desktop asked for it

**Written 2026-10-24, before any code**, per the house rule. Matthew: *"go
ahead and start on scrolling"*, on `window-gap.md`'s ordering. It is the
first iteration since §5d said nothing after `input` had a caller, so the
caller is named first: **gBASIC's `window`**, where `scroll`, `table`,
`tree` and `memo` are all a viewport onto more rows than fit, and Matthew's
hope that whisker serves a desktop as well as a panel (2026-10-24). On the P4
it has a second caller, which is any list longer than 600 rows.

**Scope:** a stack may scroll along its own axis. Not a new widget kind and
not a container: **a property of a stack**, which is already the only
container whisker has. Two fields on the tree and nothing else —

```
t.overflow = WSK_SCROLL;     /* WSK_REFUSE, the default, is D10 */
t.scroll   = 120;            /* pixels along the axis, the caller's to move */
```

— and three small functions: `wsk_scroll_max(t)`, the furthest it may go;
`wsk_area_rows(t, &y0, &y1)`, the band-snapped rows a scroll step damages;
and the existing `hit`, `rows` and `part`, which learn the viewport.

**Why a property and not a kind.** Studio's `scroll` wraps one child, and that
child is always a column. whisker has no nesting (D3), and a stack *is* a
column, so the wrapper has nothing to wrap. `table`, `tree` and `memo` are
then each a scrolling stack of rows, which is the order `window-gap.md` gave.

**The viewport is the area.** The content is the stack laid out at its
natural extents — padding, widgets, gaps, padding — and slid back by
`scroll`. A stack whose content fits its area lays out **exactly** as it does
today, byte for byte, which is the control on everything below: scrolling
changes nothing until there is something to scroll.

**Five decisions, made here because they are cheap to state and expensive to
retrofit.**

1. **The caller holds the offset (D5).** whisker remembers nothing between
   calls, so there is no momentum, no drag tracking and no wheel: a wheel
   click or a finger's travel is the host's, and the host turns it into a new
   `scroll` before asking for a picture. That is the typing loop's shape
   (§5d) and D7's: on Linux the mouse wheel and a drag stand in for the
   finger.
2. **Out of range is refused, not clamped.** `scroll < 0` or past
   `wsk_scroll_max` is `WSK_E_SCROLL`, before a byte. The argument is D10's
   and D8's: clamping is a substitution, and the caller is the one that knows
   whether an overshoot is a bug or a bounce. Clamping is one line for a
   caller that wants it, and `wsk_scroll_max` is there so it is one line.
3. **whisker clips by arithmetic, and only what arithmetic can clip.** There
   is no `clipPath` on `/w0` (§2.4), and `/w0`'s row clip is both a property
   of one display system (§2.8) and *vertical only today* — the layout model
   must not lean on either. So a widget half in view is drawn **cut**: its
   box is intersected with the viewport, which is integer arithmetic on a
   rectangle. **Text cannot be cut that way**, so text is drawn **whole or
   not at all**: it appears when its cell is wholly inside the viewport and
   not before. The corner marks and the caret go with the text. A flat
   substrate's price, recorded rather than hidden: a label pops in at the
   edge instead of sliding in.
4. **Nothing outside the viewport answers `hit`.** A widget scrolled off the
   top still has a rectangle, and that rectangle may sit over a neighbouring
   stack. A hit test that consulted it would name a widget the person cannot
   see — the gap-is-nothing argument of §5b, one level up.
5. **`rows` is clipped too**, and a widget wholly out of view contributes no
   rows: asking to repaint only such widgets is `WSK_E_EMPTY`, which is the
   truth — nothing visible changed.

**What a scroll step costs is already priced** (`tools/evidence/scroll/`,
corrected against the P4 2026-10-11): the bytes track the viewport, not the
list, and a step damages the whole viewport. So a scroll is a repaint of
`wsk_area_rows`, which is a composite repaint whenever another stack shares
those bands — §5c's machinery, unchanged. The one new cost is that two
widgets at the edges are drawn cut, which is at most two boxes.

**Done means:**

1. **Bytes track the viewport.** A 200-item scrolling list draws the same
   document as a 20-item one at the same offset — and the control is that
   the same 200 items, not scrolling, are refused (`WSK_E_FIT`, D10), so the
   overflow being scrolled is real.
2. **A list that fits is byte-identical to one that does not scroll** — the
   control on the whole iteration, and the reason `WSK_REFUSE` is zero.
3. **Nothing crosses the viewport, at the pixels.** A scrolled pane between
   two neighbours, through RV-9's rasteriser: every pixel outside the pane is
   identical to the unscrolled picture, and the control is that pixels
   inside it changed.
4. **A cut widget has its box and not its text**, and the control is the same
   widget, wholly in view, with its text.
5. **`hit` sees the viewport.** A point inside it names the widget drawn
   there, and after scrolling one item the same point names the next one; a
   point over a scrolled-off widget's rectangle names nothing — the control
   being that the unscrolled tree names it there.
6. **Out of range is refused** with `WSK_E_SCROLL` and nothing written, at
   `-1` and at `max + 1`; `0` and `max` are drawn.
7. **`rows` is clipped**: a widget scrolled wholly out is `WSK_E_EMPTY`; one
   cut by the edge gets the viewport's side of the band, not its own.
8. **§7's question, answered with a number**: which profile scrolling is in,
   what it costs, and that the reduced build refuses it by name.
9. Module rules and the double-link, as §5 criterion 7.
10. A person looks at it.

**Explicitly not in iteration 5:** a scroll *bar* (a position mark is
something a caller can compose as a sized widget in a stack beside the pane,
from `scroll` and `wsk_scroll_max`; whether whisker should draw one waits for
somebody to want it), momentum, a second axis in one stack, scrolling a
composite as a whole, `table`, `tree` and `memo` themselves — each is a
scrolling stack and each is its own question — and anything a host does to
turn a gesture into an offset.

### What it came to, 2026-10-24

Built, the same day, criteria 1–9 met and 10 waiting for Matthew's eye.
**219 checks** in `src/run.sh --module`, where §5d and D10 left 168: 40 in the
suite, 9 at the pixels, 1 profile control and 1 module link. Not a byte of
any existing document moved — the five §5e controls that compare against the
non-scrolling path are the assertion, and `git status` on the goldens is the
other one.

**At the pixels** (`scroll_pane.ppm`): a 200-row list in a pane between a
toolbar and a status line, scrolled 12 rows. **17,191 pixels changed inside
the pane and 0 outside it.** Row 0's box is cut at the top in its own fill
with no ink in it; row 1's label is there. And a *banded* scroll step — a
composite repaint of `wsk_area_rows`, 40..144, which carries the status line
because it shares the last band — leaves the screen **byte-identical** to a
full redraw. 538 bytes a step.

**Three things the building found, and none was in the design above.**

1. **A rectangle is four shorts, so a stack ends at row 32,767.** Found by
   timing a 20,000-row list, which drew 17 KB of rows from the wrong places
   with no error: rows past the limit wrapped to negative coordinates and
   some wrapped into view. Now refused, `WSK_E_FIT` naming the row that
   would wrap — 1,200 rows of 24 are accepted, 1,400 refused at 1,258. The
   non-scrolling path always had the same limit and never met it, because
   D10 keeps a stack inside its area and no screen is 32,767 rows tall.
2. **A document costs the square of the list.** `wsk_rect` lays out from
   the top of the stack every time, which is D2's protection against two
   layouts drifting, so `wsk_part` is quadratic. Measured on the host: 0.11
   ms for 200 rows, 5.2 ms for 2,000. Fine for a pane, wrong for a table.
3. **Both have the same answer, and it is D5's: hand whisker the slice.**
   The caller holds the list; whisker only needs the rows in view.
   `wsk_slice(pane, total, size, scroll, &first)` is the arithmetic for rows
   of one size — which rows, how many, and the offset into them — and the
   document it produces is checked **byte-identical to the whole list's at
   nine offsets**, with a control that a slice one row out differs. A
   hundred thousand rows, two million rows down, hands over a handful. It is
   a shortcut to the same picture, not a second layout.

**§7's question: 496 bytes, in the default, out of `WSK_MINIMAL`.**
`module_shape.c` is 4,168 bytes without scrolling and 4,692 with; with
`-DWSK_NO_SCROLL` it is 4,196, the 28 being the refusal (`WSK_E_KIND`,
`which = -1` because a scroll belongs to the stack rather than to a
widget). The C5 profile is unchanged in what it draws and refuses a
scrolling stack by name, checked in `src/run.sh` beside the field and the
mark. A P4 program that never scrolls may define `WSK_NO_SCROLL` itself.

**The board program is written and not yet run.** `src/module_scroll.c`,
`wscroll`: ten thousand rows in a pane, dragged with a finger, built a
slice at a time on the stack — the program holds no rows at all. It links
as a module at 6,628 bytes, position independent, and its own chain to
`write()` is **1,856 bytes**, so with the rasteriser's ≥4,528 it wants more
than 6,384: declare 8,192 until RV-9 bisects it. It times every drag frame
twice, the repaint alone and the finger's report to the last byte, which is
the measurement `tools/evidence/scroll/` could only derive. Before the
board, `tools/evidence/drag/` runs the module itself here against RV-9's
window and a scripted finger: a 300-row drag ends on row 6, and a tap at
y 330 is named `r11` and lands on the row labelled 11.

**Recorded for Matthew rather than ratified**, because the ledger holds only
what he has agreed: the five decisions above (the caller holds the offset;
out of range is refused, not clamped; text whole or not at all; nothing
outside the viewport answers `hit`; `rows` is clipped), and that scrolling
is in the default profile and out of the C5's.

### On the board, 2026-11-11

`wscroll` ran on the P4 with Matthew dragging. Staged in RV-9's tree
(`modules/wscroll/`, `whisker.h` refreshed to `c109eee`) and **fetched onto
the card over WiFi rather than flashed**, so the GT911 kept scanning — the
first whisker program to reach the board without costing a power cycle.
Declared 8,192 bytes of stack and ran without overflow; not bisected.

| pane | drag frames | repaint mean / worst | finger to pixels, worst | what the person said |
|---|---|---|---|---|
| 112 rows | 67 | **37.5 / 39.6 ms** | **42 ms** | "works very nicely" |
| 552 rows (the screen below the header) | 116 | 228.7 / 235.8 ms | 236 ms | "not super smooth but it works" |

- **The derivation was close and on the wrong side.** `tools/evidence/scroll/`
  said a pane of ~110 rows repaints inside a 30 fps frame; measured, 112 rows
  is 37.5 ms, about 27 fps, and every frame was over 33. Twelve per cent
  optimistic — near enough that a person called it smooth, not near enough to
  quote "30 fps" again. **The figure to quote is 37.5 ms for 112 rows.**
- **A screen of rows costs more than the 175 ms "full redraw".** 552 rows of
  whisker buttons took 229 ms. The 175 was measured on a different, lighter
  document, so it is not a bound on a dense one — CLAUDE.md's rule about
  checking what a figure was derived from, met again. Per row the two runs
  are 0.33 and 0.41 ms, so the cost is roughly the rows repainted; where it
  goes between whisker's emit and RV-9's rasteriser is **not bisected**.
- **`hit` through a scrolled pane named the right rows.** A tap at (580, 77)
  at offset 0 was `r0`; after a drag, (588, 125) was `r7`, both by the row
  arithmetic. The selection drew in its orange, which Matthew saw; which
  label his finger was on was not asked, so the name is checked against the
  geometry and not yet against an eye.

What it settles for the design: a **pane** scrolls smoothly on the P4 and a
**screen** steps, as §2.2's arithmetic said it would, and the line between
them sits a little under 112 rows rather than at 110. Nothing in §5e's five
decisions moved.


---

## 5f. Iteration 6 — nesting, because a window is a tree

**Written 2026-11-11, before any code.** D17 (nesting is built), D19 (the id
is prime and every widget is also reachable by path) and §9.9 (layout before
the toolkit) are the decisions behind it.

### Scope

A widget may be a **stack**: a new kind, `WSK_STACK`, whose contents are
another tree laid out inside the widget's own rectangle. Everything that
walks a tree — check, layout, render, hit, rows, find — descends into it.
Not in this iteration: wrap (D18, next), alignment across the axis, the
toolkit.

### How a child is named: an index, not a pointer

A widget gets `short sub`, an **index** into an array of trees the caller
supplies once, on the root: `t.nest = trees; t.nests = N`. A pointer would be
simpler to read and is what a desktop toolkit would use, but **a pointer in a
`static const` panel is an address in rodata**, and that is exactly what an
RV-9 module may not link (§4.1). With an index, a panel stays `static const`
in a module — `{ .kind = WSK_STACK, .id = "toolbar", .sub = 1 }` — and the one
pointer, `nest`, is set at runtime, as `item` already is. It is also closer to
how gBASIC's record would be walked: a flat list, children by position.

`sub` fits in the padding `wsk_widget_t` already has: the struct stays 64
bytes.

A child tree is **laid out in a copy** whose device, area and `nest` come from
the parent — the area being the stack widget's rectangle — so a caller sets
only what the child *is*: axis, pad, gap, justify, overflow, scroll, colours,
font, items. `wsk_nest_init(child, parent, axis)` starts a child with the
parent's look; nothing is inherited silently.

### The rules

1. **A stack's natural extent** (when `size` is 0) is its content: along its
   own axis, the sum of its children and gaps; across, the largest child; plus
   its padding both ends. A toolbar row in a column is as tall as its tallest
   button and its padding. **Except along the axis a stack scrolls on**, where
   it asks only for its padding: being shorter than its content is what a
   scrolling stack is for, so its extent there comes from `size` or `weight`.
   (Found by the first test of a nested pane, which the root refused because
   the pane had asked for all 198 rows of its list.)
2. **D10 holds at every level.** A nested stack whose children want more than
   its rectangle is refused, `WSK_E_FIT`, naming the widget — unless it scrolls.
3. **Clipping accumulates.** A scrolling stack's viewport cuts everything
   inside it, at any depth; a widget inside a nested stack inside a scrolled
   pane is cut by the pane. The rectangle is cut by arithmetic and text is whole
   or not at all (D12) — against the intersection of every viewport above it,
   along both axes.
4. **The id is prime (D19)**, document-unique across the whole tree, so every
   lookup by id descends. **A path** is ids from the root, `/toolbar/save`,
   checked link by link: refused if `save` is not inside `toolbar`. An id may
   not contain `/`. A stack is a widget: its id names **the branch**, and its
   rows are its whole rectangle, so `rows("/main/sidebar")` repaints a subtree.
5. **`hit` returns the deepest widget under the point** — a leaf, or a stack
   when the point is in that stack's padding or gaps. In the root's padding,
   still nothing. `wsk_hit` keeps its old answer, an index in the root, so
   every flat caller is unchanged; `wsk_hit_in` returns the index *and* the
   tree it is in, and `wsk_hit_id` returns the id from any depth.
6. **Refused, by name** (`which` the widget, or -1): a `sub` out of range or a
   tree with no `nest` (`WSK_E_KIND`); a tree used twice, which would draw the
   same ids twice (`WSK_E_KIND`); deeper than `WSK_DEPTH_MAX`, which is also
   how a tree that contains itself is caught (`WSK_E_DEPTH`).
7. **In the document**, a nested stack is a `<g>` only when it has something
   to say — an `id` (when ids are on), a different font or ink — and a filled
   rectangle behind its children only when its widget has a `fill`. A stack
   that says nothing costs nothing. The `<g id>` is what the browser client
   will replace (§9.7).

### Profile (§7's question)

`WSK_NO_NEST`, in `WSK_MINIMAL`: the C5 keeps flat stacks (D17 narrowing D3)
and refuses `WSK_STACK` by name. The nesting code sits behind that macro in
every shared loop, so the minimal build is **the same code it was**, and its
module size is the evidence.

### Done criteria

1. **No flat tree moves.** All 219 checks pass, every golden byte-identical,
   and the PPMs compare equal to the ones made before the change.
2. A column holding a toolbar row, a body and a status row lays out to the
   rectangles the rules give, written out by hand in the test.
3. A size-0 stack takes its content's extent, along and across.
4. `hit`: the deepest widget; a stack in its own gap; **nothing** in the root's
   padding (the control); `wsk_hit` on a flat tree unchanged.
5. ids and paths: a nested id found; `rows` of a leaf and of a branch; a path
   resolved, a wrong chain refused, an id with `/` refused.
6. The refusals in rule 6, each with a control that the same tree minus the
   fault is accepted.
7. A scrolling list nested between a header and a footer, and a row nested
   inside a scrolled pane, cut by the pane.
8. The profile: `WSK_MINIMAL` byte-identical on the shared panel, refusing a
   nested tree as the control; the cost of nesting in bytes.
9. Through RV-9's rasteriser, a nested panel as a PPM, for a person to look at.
10. It links as a module, double-linked; and **the stack**: recursion adds to
    the rasteriser's depth on `/w0` (CLAUDE.md), so whisker's own chain for a
    nested document is measured and printed, not guessed.


### What it came to, 2026-11-11

Built the same day, criteria 1–10 met except a person looking at the
pictures and a run on the board. **286 checks** in `src/run.sh --module`,
where §5e left 219: 55 in the suite, 8 at the pixels, 1 XML, 1 profile
control, 2 module links. `host/linux/run.sh --test` still passes.

**No flat tree moved** (criterion 1): the 219 earlier checks pass unchanged,
and every saved output — ten PPMs, six SVG documents — was compared byte for
byte against a copy taken before the first line changed. All identical.

**At the pixels** (`nest_window.ppm`, `nest_pressed.ppm`): a toolbar row, a
body row holding a scrolling list beside a column of buttons, a filled status
row. Scrolling the list, three levels down, changed 8,425 pixels inside it
and **0 outside** — not the column beside it, which shares every one of its
rows. The list's first row is cut at the pane's edge in its own fill, with no
ink. A banded repaint of the branch **by path** (`/body/left`), and of one
button two deep, each leave exactly what a full redraw does.

**Three things the building found.**

1. **A scrolling stack must not ask for its content along its axis.** The
   first nested pane was refused by the root because the pane, measured by
   rule 1, wanted all 198 rows of its list. Rule 1 now says so (above).
2. **Depth has to be refused before layout.** Natural size measures every
   tree beneath a stack, so a chain one past the limit was measured short from
   the root and long from the level below, and its refusal came out as
   `WSK_E_FIT`. A structural pass now refuses it as `WSK_E_DEPTH` first. A
   cycle never reaches it: every tree in a cycle is inside two stacks, and is
   refused as that.
3. **A row with no padding cuts the last character of every label.** Not
   nesting's: a widget in a row is its text's width plus padding, and a
   label wants two pixels of slack, so at `pad = 0` "OK" draws "O". True of a
   flat row since §5 and never met, because every row had padding. **Fixed
   the same day** by giving a label all of its width rather than widening
   every row widget by two pixels: no golden and no picture moved, which says
   the slack had only ever mattered in this one case.

**§7's question.** Nesting is **1,780 bytes** of the default profile
(`module_shape.c` 6,608 with it, 4,732 with `-DWSK_NO_NEST`); with it off the
refusal costs 40, and `WSK_MINIMAL` is 28 bytes larger than before, the same
refusal. The bulk is real work — recursion stops the compiler inlining the
emit loop, plus the recursive check, id and path lookup, the child copy and
clipping by every viewport above. A tree copied field by field was 460 bytes
of it; a byte loop the compiler is told not to turn into `memcpy` is a few
dozen.

**The stack, measured** (criterion 10, `tools/evidence/stack/`). Drawing is
now recursive, and a call graph cut at its first cycle counts the loop once,
so the tool prints the rest: **each level of nesting adds 256 bytes** —
`wsk__items` 112 and `wsk__stack` 144 — all of it live while RV-9's
rasteriser runs beneath. The nested branch was moved out of line for this:
inside the loop, its child copy sat in every stack's frame and cost flat
programs 144 bytes for nothing. Flat programs now pay 640 (one stack) and 960
(a composite), from 560 and 800. `wnest`, three levels deep, is 2,288 of its
own; with the rasteriser's ≥ 4,528 it wants more than 6,816, so declare
8,192 until the board says otherwise.

**`wnest`** (`src/module_nest.c`) is the board program: the window above at
1024×600, a tap naming the deepest widget and its tree, a button pressed by
repainting only its rows, found by id at any depth. It links at 9,040 bytes,
position independent.

**On the P4, the same day**, fetched to the card over WiFi and run with
Matthew tapping: seven taps, each named the widget the layout puts there —
`back` and `go` in the toolbar row; `i2`, `i3`, `i5` in the list two levels
down; `yes` and `no` in the column beside it — and each pressed by a
repaint of its own rows only. Declared 8,192 bytes of stack; ran without
overflow; not bisected. No tap landed in a gap, so a stack answering for
its own padding was not seen on the glass (it is in the suite).


---

## 5g. Iteration 7 — wrap, the third answer to "it does not fit"

**Written 2026-11-11, before any code.** D18: `overflow` is one setting with
three answers — refuse (D10), scroll (§5e), wrap — and text is not special.
This iteration is wrap for **any** widget. A paragraph as *one* item, split
into words at layout, is the next one (§5h, to design): a widget's text is 32
bytes inline, a paragraph is longer, and where its words live is the same
static-panel question `nest` answered with an index.

### The rules

1. **`overflow = WSK_WRAP`.** Items are placed along the stack's axis; one
   that would cross the end starts a **line** below (a row) or beside (a
   column). Lines are separated by the stack's `gap`, as items are.
2. **A line is as deep as its deepest item**, measured across the axis, and
   every item in it is that deep — as every item of an unwrapped stack spans
   its whole depth today.
3. **Within a line, the rules of an unwrapped stack**: `weight` shares the
   line's leftover among that line's weighted items; with none, `justify`
   places it — START is a ragged-right paragraph, CENTER centred lines.
4. **What a wrapping stack asks for.** Along its own axis, only its widest
   item and its padding: it takes what it is given and wraps to fit, so
   asking for its content in one line would mean never wrapping. Across, the
   depth of its lines **when wrapped to the space it will get** — which its
   parent knows when it lays out (the parent's own span across), so the
   measurement carries that space down. Where nothing above knows it, a
   wrapping stack is measured as one line.
5. **D10 holds.** An item wider than the whole line is refused, `WSK_E_FIT`,
   naming it — a word is never broken, since breaking it is substituting.
   Lines deeper than the area are refused naming the first item that does
   not fit; a text window is a wrapping row **inside a scrolling column**
   (D17, D18), not a stack that both scrolls and wraps.
6. **Nothing else changes.** `hit`, `rows`, render and the viewport all ask
   `wsk_rect`, and wrap is only a different `wsk_rect`. An unwrapped tree lays
   out byte for byte as before.

### Profile

In the default; out of `WSK_MINIMAL` (`WSK_NO_WRAP`), refused by name, with
`which = -1` as a scroll is — the C5's panel is a fixed readout. Cost measured.

### Done criteria

1. Every existing check and golden unchanged.
2. A wrapping row of buttons lays out to rectangles written by hand: where
   each line breaks, each line's depth, each item's place.
3. Weight and justify per line, each with a line that has none.
4. A wrapping row in a column takes the depth of its lines at the width the
   column gives it; the same row at a different width wraps differently.
5. Refusals: an item wider than the line; lines deeper than a fixed area —
   each beside the same tree accepted.
6. A paragraph of one label per word, wrapping, inside a scrolling column:
   the text window, by composition, at the pixels — a person looks.
7. `hit` and `rows` on a wrapped item; a repaint of one word is byte-identical
   to a full redraw at the pixels.
8. Profile: `WSK_MINIMAL` refuses a wrapping stack, byte-identical otherwise;
   the cost in bytes. Module links, double-linked.


### What it came to, 2026-11-11

Built the same day; criteria 1–8 met except a person looking at the
picture. **319 checks** in `src/run.sh --module`, where §5f and the label fix
left 289: 23 in the suite, 9 at the pixels, 1 XML, 1 profile control, 1
module link. Every saved output before the first change — ten PPMs, nine SVG
documents — compared byte for byte afterwards: identical.

**At the pixels** (`wrap_text.ppm`): a text window by composition alone —
51 one-word labels in a wrapping row, inside a scrolling page, under a
title. It reads as a paragraph; scrolled 16 rows, its first line is above the
page's edge and gone whole (D12). One word, recoloured and repainted alone
(rows 104..136, 416 bytes), leaves exactly what a full redraw does.

**Found.**

1. **The check must name the item no line can hold before the line that
   runs out of depth.** In a 60-wide area every item takes a line, so the
   lines ran out at Gamma before the check reached Epsilon, which no height
   would fix. Widths are now checked first.
2. **One `gap` both ways makes text look double-spaced.** Words want a
   space's width between them; lines want much less, and a wrapping stack
   uses the same `gap` for both — so the paragraph above had 8 rows between
   lines of 24. **Fixed the same day, on Matthew's word:** `lgap`, the gap
   between lines, `WSK_SAME` (the word gap) unless set — so every wrapped
   stack already built keeps its spacing, and a paragraph says `lgap = 0`.

**§7's question: 752 bytes, in the default, out of `WSK_MINIMAL`**, which
refuses a wrapping stack by name (`which = -1`, as a scroll). The C5's build
is 4 bytes larger, that refusal.

**Not measured:** a wrapping stack is laid out by walking its lines from the
start for every item, so a document of one is quadratic in its words, as a
stack already was in its widgets (§5e). Fifty-one words drew in 1,169 bytes;
a page of five hundred would want §5h's paragraph, or a slice.


---

## 5h. Iteration 8 — a paragraph as one item

**Written 2026-11-11, before any code.** §5g made a text window out of one
label per word: right in rule, wrong in storage — 64 bytes a word, and 32
characters at most in any one widget. D18 said text is items "in rule, not
in storage"; this is the storage.

### The rules

1. **Strings live beside the tree, by index.** The root gets `str`, an array
   of string pointers, and `strs`, set at runtime and carried into every
   nested copy as `nest` is. A new kind, **`WSK_TEXT`**, names its string by
   index in `.sub`. A panel stays `static const`: the array of pointers is
   built at runtime, in RAM, which a module may do — what it may not have is
   a table of addresses in rodata (§4.1).
2. **In a wrapping row, a text item's words are units of the flow** (§5g):
   each is placed by the same rule as an item, a line breaks between two of
   them, and other items — a button, a field — may sit among the words. A
   word is its text's width, no padding; `gap` is the space between words.
   Words carry no weight; `justify` places a line's leftover as ever.
3. **Anywhere else a text item is a long label**: one line, centred,
   truncated as a label is.
4. **A word wider than a whole line is refused**, `WSK_E_FIT` naming the
   item — never broken (§5g rule 5). A string the window cannot draw is
   `WSK_E_TEXT`, as a label's is. A text item in a wrapping *column*, whose
   words would stand one per line, is refused, `WSK_E_KIND`.
5. **Fewer bytes on the glass.** Words of one item on one line, separated in
   the string by exactly one space while `gap` is exactly one character's
   advance, are one `<text>` — a run — rather than one per word. That is
   the common case, and it is what keeps a page of prose under `SRC_MAX`.
6. **`hit` names the text item** when the point is on any of its words, and
   `wsk_hit_word` says which word. **`rows` of a text item** are every line it
   is on; `wsk_rect` of one is the box around all its words.

### Profile

`WSK_NO_TEXT`, in `WSK_MINIMAL`; refused by name. Cost measured.

### Done criteria

1. Every earlier check and golden unchanged.
2. A text item wraps where §5g's word labels wrapped, rectangle for
   rectangle, at two widths — the same layout from a fraction of the storage.
3. A button inline among words lays out where the rules put it.
4. Runs: the paragraph's document is smaller than the same words as labels,
   says the same characters at the same places (checked at the pixels:
   byte-identical screens), and falls back to a word at a time when the gap
   is not one advance — a control.
5. Refusals: a word wider than the line, a bad character, a text item in a
   wrapping column, a string index out of range; each beside its control.
6. `hit` and `wsk_hit_word`; `rows` of a paragraph spanning lines.
7. Outside a wrapping row: a long label, truncated.
8. Profile: `WSK_MINIMAL` refuses it, byte-identical otherwise; cost; module
   links, double-linked.


### What it came to, 2026-11-11

Built the same day; criteria 1–8 met. **349 checks** in `src/run.sh
--module` (321 before): 23 in the suite, 3 at the pixels, 1 profile control,
1 module link. Every output of the commit before — 21 files — compared byte
for byte against the same run after: identical.

**The measurement that matters**: the 51-word paragraph of §5g, as **one
text item**, draws **exactly the pixels** the 51 word labels did — and in
**610 bytes of document, against 1,415**. Runs are most of that: a line of
words is one `<text>`. In the suite, eight words: two runs against eight
labels, 271 bytes against 394; with a gap that is not one advance, a word at
a time (the control).

**One structural change on the way**: the measuring functions took `nest`
beside the tree because a caller's child tree carries none; text needs `str`
the same way, so they now take the tree that carries both — the root or a
laid-out copy — instead of a list of its fields.

**§7's question.** Text items are **1,104 bytes** of the default
(`module_shape.c` 8,844, and 7,740 with `-DWSK_NO_TEXT`); wrap, which now
walks words as well as items, is 2,044. `WSK_MINIMAL` is 3,548, 12 bytes
more than before, which is the refusal.

**And so the default is now heavy for a small panel.** `module_shape.c` was
4,692 bytes before nesting and is 8,844 with nesting, wrap and text. The
C5 is untouched — it is `WSK_MINIMAL` — and a desktop will not notice; but
every whisker module on the P4 pays it, whether it nests, wraps or writes a
paragraph or not. Each has a switch (`WSK_NO_NEST`, `WSK_NO_WRAP`,
`WSK_NO_TEXT`), and §7.5 foresaw this: *"the right answer may eventually be
that the small profile is the one with a name."* A middle profile — a
panel's worth — is the obvious next profile, and is a decision.


---

## 5i. Iteration 9 — the toolkit's first: press, click, drag

**Written 2026-11-11, before any code.** §8 is the design; this is the
iteration, and the two places building it corrected §8.

### What §8 got wrong, found by reading the code

- **The toolkit may not write a widget.** §8.6 had it set a held button's
  mark — but a widget may live in a `static const` panel, which on RV-9 is
  flash, and a write there faults. **Trees are always built at runtime**
  (they hold pointers), so every piece of toolkit state goes in a tree: the
  held widget is **`held` on the root**, carried into nested copies as `nest`
  is, and drawn with the corner marks; a scroll is the tree's `scroll`, as
  ever. A widget is never written, so a panel stays `static const`.
- **A notice names its widget by tree and index** — `in`, `item` — as
  `wsk_hit_in` does, now that stacks nest (§5f), rather than by stack number.

### The API

    wsk_ui_t ui;               /* the caller's: whisker keeps nothing */
    wsk_ui_init(&ui, &root);
    n = wsk_feed(&ui, &ev, note, max, &y0, &y1);
    if (y1 > y0) wsk_render_rows(&root, y0, y1, sink, budget);

An event is §8.4's `wsk_event_t`; this iteration handles `DOWN`, `MOVE`,
`UP` and `WHEEL`, and `KEY`/`TEXT` return nothing until the field's
iteration. `wsk_render_rows` is new and small: the document for a band of
rows, which `wsk_render_clipped` always was underneath.

### The rules

1. **Press.** `DOWN` on a button holds it: `root.held` is set and its rows
   come back to repaint. `UP` over the same widget is a **`WSK_NOTE_CLICK`**;
   `UP` anywhere else is nothing. Either way the hold ends and is repainted.
   `DOWN` on anything that is not a button holds nothing, and `UP` on the same
   widget is still a click — a label or a word may mean something to the
   program; on a text item the notice's `value` is the word.
2. **Drag.** `DOWN` inside a scrolling stack — the deepest one under the
   point — arms a drag. A `MOVE` farther than `slop` along its axis (16 by
   default, from §5b's measured scatter) starts it: the hold is released, and
   from then the stack's `scroll` follows the finger, **clamped to its range
   by the toolkit** — layer 1 still refuses out of range (D11), and the
   toolkit is a caller that never asks it to. Each change is a
   **`WSK_NOTE_SCROLL`** with the new offset, and the stack's area to repaint.
   An `UP` after a drag is not a click.
3. **Wheel.** `WHEEL` scrolls the deepest scrolling stack under the point by
   `d`, clamped: a `WSK_NOTE_SCROLL`, or nothing where there is none.
4. **Repaint.** `y0..y1` is the union of every row the event changed, band
   snapped, or empty; one banded repaint per event.

### Profile

`WSK_NO_INPUT`, in `WSK_MINIMAL` — the C5 has nothing to press (D6, D16).
`WSK_PANEL` keeps it: a touch panel is what it is for.

### Done criteria

1. Every earlier check and golden unchanged; `held` unset draws as before.
2. Press, click, a release elsewhere (no click), a tap with jitter inside the
   slop (a click), a drag (scrolls, clamps both ends, no click), the wheel —
   each by a scripted sequence of events in the suite.
3. The rows each event returns, repainted alone, leave exactly what a full
   redraw does — at the pixels, for a press and for a drag step.
4. Profile: `WSK_MINIMAL` builds without the toolkit; cost in bytes.
5. `wnest` rewritten on `wsk_feed`, with a list long enough to drag, and
   shorter than it was; run on the P4 with a person.


### What it came to, 2026-11-11

Built the same day; criteria 1–4 met, 5 written and waiting for the board.
**378 checks** (355 before): 22 scripted event sequences in the suite, 6 at
the pixels. Every earlier output byte-identical — `held` unset draws as before.

**It passed first time, which is worth saying because of why**: the press,
the click rules, the slop, both clamps and the wheel are what `wscroll` and
`wnest` had been doing by hand, so the toolkit is code that had already run on
the glass, written once. At the pixels, a press, its release elsewhere and a
drag step each repainted only the rows `wsk_feed` returned and left exactly
what a full redraw does (`toolkit_press.ppm`, `toolkit_drag.ppm`).

**`wnest` on the toolkit**: its list doubled to twelve items so there is
something to drag, and the program is still 14 lines shorter — it no longer
finds, presses or repaints anything; it prints clicks and repaints rows. In
bytes, against the hand-written version built with the same header: 12,112
against 11,472, of which 384 are the six extra items, so **the toolkit costs
about 256 bytes more than doing it by hand** and adds dragging, the wheel and
the click rules. It costs nothing to a program that does not call it: every
function is `static inline`, and `module_shape.c` did not move.

**The stack**: whisker's own chain under `wnest` is 1,568 bytes, plus **304
for each level of nesting** — up from 256, because the drawing loop's frames
grew with wrap and text (§5g, §5h). Three levels deep it is about 2,180; the
8,192 declared for the board stands.

**On the P4, the same day**, fetched over WiFi and run with Matthew at the
glass: twelve clicks, each the widget under the finger — six list items,
then `i3` again after the list had moved, `yes`, `no`, `go`, `back`, `stop` —
and the list left scrolled 54 rows, so a drag scrolled rather than clicked.
A release elsewhere prints nothing by design, so whether it was tried is not
in the log.


---

## 5j. Iteration 10 — fields that edit, and focus

**Written 2026-11-11, before any code.** §8.9's second step: typing goes to
the focused field, a caret that moves, and the on-screen keyboard as the
P4's first real program.

### The problem, and the answer

§5i's rule — **the toolkit never writes a widget**, because a widget may be
in flash — meets a field whose text lives *inside* its widget. Writing it
anyway breaks the rule; sending only "a key was typed" notices hands the
editing back to every program, which is what a toolkit exists to stop.

**So editable text lives beside the tree, as `nest` and `str` do**: the
caller supplies writable buffers —

    typedef struct { char *b; short cap, len, caret; } wsk_buf_t;
    root.buf = bufs; root.bufs = N;

— and a field names one by index in `.sub`. A field **uses a buffer when the
root has buffers and its `.sub` is in range**; otherwise it is the inline,
read-only field of §5d, drawn byte for byte as before.

### The rules

1. **Focus** is `focus` on the root, as `held` is: the widget typing goes
   to. A focused field draws its caret — at the buffer's caret, not at the
   end — and the view slides to keep the caret in sight. This iteration
   focuses **fields only**; a focus mark for buttons is a later question.
2. **A tap on a field focuses it** and puts the caret at the character
   tapped. **A tap on anything else leaves focus alone** — on a touch panel
   the keyboard is buttons, and pressing a key must not take focus from the
   field it is typing into.
3. **`TEXT`** inserts its characters at the caret, if they fit the buffer
   and the window can draw them (§2.4's 32..126, no `<&>`); anything else is
   refused — nothing inserted, nothing changed. A notice **`WSK_NOTE_TEXT`**
   says the field changed.
4. **`KEY`**: `LEFT`, `RIGHT`, `HOME`, `END` move the caret; `BACKSPACE` and
   `DELETE` remove a character (a `TEXT` notice); `ENTER` is
   **`WSK_NOTE_ENTER`**; `TAB` and `BACKTAB` move focus to the next or
   previous editable field in declaration order, depth first — the order
   D0 kept stable for exactly this — with **`WSK_NOTE_FOCUS`**.
5. **Rows**: the field's own; on a focus change, both fields'.
6. **The host**: the Linux host grows `KEY`, `TEXT`, `MOVE` and `WHEEL`
   events (layer 3), so a person can type into whisker on a desktop with a
   real keyboard and drag with a real mouse.

### Profile

Part of the toolkit (`WSK_NO_INPUT`) and of the field (`WSK_NO_FIELD`); the
C5 has neither.

### Done criteria

1. Every earlier check and golden unchanged; a field with no buffer draws as
   before.
2. Insert, refuse (full buffer, bad character), move, delete both ways,
   home/end, enter, tab and backtab across nested stacks — scripted events,
   with the buffer and the notices checked.
3. A tap on a field puts the caret where the tap was; a tap on a button
   leaves focus where it was (the control for the keyboard).
4. The caret in the middle of a long field: the view keeps it in sight.
5. At the pixels: a keystroke's rows repainted alone equal a full redraw.
6. The Linux host types with a real keyboard (`host/linux/run.sh --edit`,
   a person) and its self-test feeds keys through the same path.
7. **`wkeys` on the P4**: a field and an on-screen keyboard, built on the
   toolkit — a key's CLICK becomes a `TEXT` event — run by a person.


### What it came to, 2026-11-11

Built the same day; criteria 1–6 met, 7 written and checked here, waiting
for the board. **407 checks** in `src/run.sh --module` (378 before): 37 in the
suite, 2 at the pixels, 1 module link; `host/linux/run.sh --test` adds 7 more
through the real SDL path. Every output of the commit before — 25 files —
byte-identical: a field with no buffer is §5d's field.

- **Editing**, by scripted events: insert, the all-or-nothing refusals (a
  character the window cannot draw, a full buffer), both deletes, home, end,
  enter, and Tab and Shift-Tab round three fields, one two stacks deep. A tap
  puts the caret on the character under it; a tap on a key leaves focus in
  the field — the control the keyboard rests on. At the pixels, each
  keystroke's rows repainted alone equal a full redraw, a focus change's
  two places included.
- **The host** (layer 3) grew `WH_MOVE`, `WH_WHEEL`, `WH_KEY` and `WH_TEXT`,
  and `host/linux/run.sh --edit` types into whisker with a real keyboard and
  scrolls a list with a real wheel. `q` no longer quits: it is a letter now.
- **`wkeys`** (`src/module_keys.c`), the P4's keyboard, run here first by
  `tools/evidence/keys/`, which reads each key's place out of the document
  whisker drew and taps it: "hi there", Left, Left, Del, then the digit layer
  — all as a person would.

**Two things the building found.**

1. **A whole keyboard does not fit `SRC_MAX`**: 43 keys and a field came to
   **4,298 bytes of 4,096** — the arithmetic CLAUDE.md carried ("115 bytes is
   all a field-plus-keyboard leaves") was right in kind. Answered the way a
   phone answers it, with **layers**: letters, and a 123 key that swaps three
   rows for digits and symbols; 34 keys at a time, **3,518 bytes**. The swap
   is a row's `item` pointed at another static array — trees are writable,
   widgets are never touched. The compact-keyboard decision in
   `roadmap.md` §4 is therefore still Matthew's, and no longer urgent.
2. **Struct assignment is `memcpy`, sometimes.** Twice a `wsk_rect_t` copied
   through a pointer compiled to a call the module cannot link — caught both
   times by the module build, not by a test. The toolkit now copies
   rectangles field by field (`wsk__rput`).

**Bytes**: `wkeys` is 16,596 under `WSK_PANEL` (18,984 with everything): 75
key widgets are 4.8 KB of it. Its own stack chain is about 2,500 counting
its nesting; declared 8,192.

**On the P4, the same day**, fetched over WiFi and typed on by Matthew:

    entered: hello i am matthew
    entered: hello i am matthew.  i can type 42

Letters, space, the period, and the digit layer for the 4 and the 2 — the
first text typed into an RV-9 board with no keyboard attached. The 8,192
bytes of stack held; not bisected.

Matthew's two questions after typing, and what they changed: *"I didn't see
any caps"* — there were none; **Shift** was added, one-shot as a phone's, a
third layer of static arrays (3,606 bytes on the glass); and *"what is Left
and Right?"* — they move the caret. Arrows would say so better, but `<` and
`>` cannot be drawn (§2.4) and the font has no arrows; drawing them as paths
is left for when the keyboard is revisited.

Shift on the board, the same afternoon:

    entered: My name is Matthew and I am 56 years old.

Three capitals, each one-shot, digits from the second layer and a full stop.


---

## 5k. Iteration 11 — the browser is a host

**Written 2026-11-11, before any code**, Matthew having said go and gone to
bed. §9.7: a browser is a full SVG renderer with a pointer and a keyboard,
so a page that shows whisker's documents and sends back events makes every
phone, tablet and laptop a whisker screen with nothing installed — and it
is the first desktop-tier screen (§9.9's step 4).

### The decision that shapes it: the browser is a HOST, not a new API

`host/linux/host.h` is the substrate contract — a window you write SVG to
with a row range, and events in. **The browser host implements exactly that
contract**, over HTTP, so every program written against it — `edit.c`,
`demo.c`, `input.c` — runs in a browser **unchanged**, by linking a
different host. That is the strongest test there is that the seam is in the
right place, and it costs whisker nothing: whisker does not know.

### How the contract maps

- **Out: a document and its rows.** `/w0`'s rule is that a document paints
  only its rows, over what was there. A browser that replaced the whole
  picture with each document would show a clipped repaint as a strip on
  black. So the page keeps a **canvas the size of the device**, draws each
  document into an image, and copies **only its rows** onto the canvas —
  the board's banded repaint, done by the page. The page is the host's, so
  it may do this; whisker still writes a complete SVG document every time.
- **In: events.** Pointer down, move (while pressed) and up; the wheel;
  keys a field cares about; text typed — the same `wh_event_t` as SDL's.
- **Transport, with no dependencies**: the page subscribes to
  **Server-Sent Events** for documents, and **POSTs** events, one short line
  each. Both are plain HTTP, so the server is a few hundred lines of C over
  sockets — no WebSocket handshake, no library. A browser that connects late
  is sent every document since the last full one, so it starts with the
  picture everyone else has.
- **Text.** Layout assumes a character is half its font size wide (§2.1);
  a browser's monospace is not. The page measures its monospace font and
  sets `letter-spacing` so that an advance is exactly half the size — the
  host making its renderer agree with the one whisker was written for,
  which is the host's job (§2.8). Not CSS in whisker: in the host's page.

### Done criteria

1. `host/web/` implements `host.h`; `edit.c` and `demo.c` link against it
   with no change to either.
2. A headless check, no browser: the page is served; a subscriber receives
   the first document; a POSTed press and typed text reach the program, and
   the document that comes back carries what was typed.
3. A real browser, headless Chrome in a throwaway profile: the page draws the
   program, a scripted click and typing change it, and a screenshot is left
   for a person (Matthew, in the morning).
4. A clipped repaint at the pixels: the canvas after it equals the canvas
   after a full redraw (the board's banded rule, kept by the page).
5. Nothing in `src/` changes; every check there still passes.


### What it came to, 2026-11-11 (overnight)

Built the same night; criteria 1–5 met. `host/web/host_web.c` is about 330
lines of C over sockets and one page of JavaScript, and `host/web/run.sh
--test` runs two sets of checks:

- **Without a browser** (`test.py`, 12 checks): the page is served; a
  subscriber is sent the whole picture first; typed text comes back as a
  **clipped** repaint of the field's rows; Tab and typing reach the second
  field; a click in the list arrives as a CLICK; a page that subscribes late
  is sent the picture since the last full document and sees what was typed
  before it came.
- **In headless Chrome** (`chrome.mjs`, 6 checks, a throwaway profile, driven
  through the DevTools protocol with Node's own WebSocket): real pointer and
  key events type "Hello web", click the city field, type "Paris" and press
  Enter, and the program prints `enter  city = "Paris"`. Then the check only
  a browser can make: **the canvas built from those clipped repaints equals
  the canvas after a full redraw, pixel for pixel — 0 differ.** The page keeps
  the board's banded rule exactly.

**`edit.c`, `demo.c` and `input.c` link against the web host with no change**
— which is the claim this iteration set out to test about where the seam is.
`edit.c` gained one branch, for `WH_EXPOSE`, which the SDL host never sends.

**Text**: the page measured its monospace at 0.6021 of the font size and set
`letter-spacing: -0.1021em`, so a character is exactly half its size wide,
as whisker lays it out; in `web_typed.png` the caret sits exactly after the
last letter of "Paris", which is the visible proof.

**Added to the contract**: `WH_EXPOSE`, X's Expose for X's reason — a screen
has come that has not seen the picture. The web host sends it when a page
subscribes.

**Not done, and named:** a phone's on-screen keyboard does not open for a
canvas (a hidden input would be needed, or a whisker keyboard like `wkeys`);
the page replaces pixels and so does not yet use the ids to patch elements
(§9.7's optimisation); and nothing here has been tried from a second machine,
though the host listens on every interface for exactly that.


---

## 5l. Iteration 12 — overlays: a menu over the window

**Written 2026-11-12, before any code.** `window-gap.md` §3 named this the
one item that touches the renderer's model rather than adding a branch to
it: `menu`, `popup`, `item` and `choice` all draw **on top of** other
widgets. Matthew: *"let's move ahead"*, and *"ensure whisker is as
maintenance free as reasonably possible"* — so the smallest model that
answers it, and no more.

### The model

**An overlay is a tree** — any tree in `nest`, laid out like any other —
**opened over the root at a place**: `root.over` is its index (or
`WSK_NONE`), and `root.ox, oy, ow, oh` is where it sits. One at a time; a
submenu is a later question.

1. **Placement** is layer 1 and pure: `wsk_over_open(root, sub, anchor)`
   sizes the overlay by its content — its widest item and its items' sum,
   with padding, never narrower than the anchor — and puts it **below the
   anchor**; if there is no room below, **above**; and moved left as far as
   it must to stay on the screen. Taller than the screen is refused,
   `WSK_E_FIT` (D10) — unless the overlay's own tree scrolls, in which case
   it is given the screen's height and scrolls.
2. **Drawing**: in the same document, **after** the root, so it is on top;
   with a **backing of its own** — the overlay's `bg`, under its items —
   because, unlike a stack, it lies over widgets rather than over the scene.
   A band repaint draws whatever of both lies in its rows, in that order, so
   repainting under an open menu stays right (§3's question, answered by
   the order of the document, which the board's band rule already keeps).
3. **Hit**: an open overlay is asked **first**. A point inside its
   rectangle is answered by it — a widget, or nothing in its padding — and
   **never falls through** to the widget beneath. Ids and paths find widgets
   in it as anywhere else (D19).
4. **The toolkit** (§5i): `wsk_ui_open(ui, sub, "anchor")` opens one under a
   widget. While it is open, a press **outside** it closes it, is a
   **`WSK_NOTE_CLOSE`**, and goes no further — the tap that dismisses a menu
   must not also press what is under it. A click on a button **in** it is
   the CLICK, and closes it (a menu's choice is made once). Escape
   (`WSK_KEY_ESCAPE`) closes it.
5. **What it is not**: a `choice` widget (a drop-down holding a selection)
   is not built here — it is a button whose click opens an overlay and whose
   label the program sets from the CLICK, which is program glue until a
   caller needs it to be whisker's.

### Profile

`WSK_NO_OVER`, in `WSK_MINIMAL`; `WSK_PANEL` keeps it — menus are a touch
panel's business too.

### Done criteria

1. Every earlier check and golden unchanged; no overlay draws as before.
2. Placement by hand: below, flipped above near the bottom, moved in from
   the right edge, too tall refused and the scrolling control accepted.
3. Document order: the overlay's backing and items come after the root's.
4. Hit: an item in it; its padding is nothing and **not** the widget beneath
   (the control); outside it, the widget beneath.
5. Toolkit: open, choose (CLICK then CLOSE, closed, rows); dismiss outside
   (CLOSE, and no click on the widget beneath — the control); press an item
   and slide off (no click, still open); Escape.
6. At the pixels: opening and closing, each repainted in its rows alone,
   equal a full redraw; closing leaves exactly the screen before opening.
7. A program a person can try: `edit.c`'s Save opens a menu, in SDL and in
   the browser, unchanged hosts.


### What it came to, 2026-11-12

Built the same evening; criteria 1–7 met. **433 checks** in `src/run.sh
--module` (407 before): 21 in the suite, 5 at the pixels; the browser check
grew by 2. Every output of the commit before — 26 files — byte-identical.

- **Placement**, by hand: under File, 0,40 106x108 — as wide as its anchor,
  as deep as its items; from a small anchor low on the right, flipped above
  and moved in from the edge; a menu taller than the screen refused, and the
  same menu, scrolling, given the screen's height.
- **The open question answered**: `window-gap.md` §3 asked whether a band
  repaint under an open menu stays right. It does, by the order of the
  document alone — the overlay after the root, on its own backing — and the
  board's band rule needs nothing new: at the pixels, a menu opened and then
  closed, each repainted in its own rows, equals a full redraw each time, and
  **closing leaves exactly the screen there was before it opened**.
- **Nothing falls through**: a point in the menu's padding is nothing, where
  with it closed the button beneath answers (the control); a press off the
  menu closes it and is no click on what is under it.
- **A person can try it**: `edit.c`'s Save opens "Save now / Save as... /
  Discard" — in SDL and in the browser, the hosts unchanged but for Escape,
  which the page now sends (`WH_KEY_ESCAPE`) and which closes a menu. Headless
  Chrome clicked Save, chose "Save now", and the canvas still equalled a full
  redraw afterwards (`web_menu.png`).

**§7's question**: 892 bytes to a toolkit program (`module_nest.c` against
`-DWSK_NO_OVER`); a small panel's default build grew about 800, to 9,640, and
`WSK_PANEL`'s to 7,540, since every document and every hit now asks whether an
overlay is open. `WSK_MINIMAL` is 28 bytes larger, the root's new fields being
set; it draws byte for byte as before. Out of `WSK_MINIMAL`, in `WSK_PANEL`.

**Not built, and named**: `choice` as a widget (a program's glue for now); a
submenu (one overlay at a time); and a focus model for menus from the
keyboard (arrows through items) — that waits for focus on buttons.


---

## 5m. Iteration 13 — check, selection, and focus on buttons

**Written 2026-11-12, before any code.** §8.9's third step, and the three
small things a real form needs that whisker still lacks: a **checkbox**
(`window-gap.md`'s `check`, 5 sites in Studio), a **selected row** in a list
(`table`, `tree` and every list that is a choice), and **Tab reaching
buttons** — today it reaches fields only (§5j rule 1).

### The rules, each answering to "the toolkit never writes a widget"

1. **`WSK_CHECK`**: a box and its label. Whether it is ticked is **state**,
   so it lives where editable text does — beside the tree, in the caller's
   memory: `root.state`, an array of bytes, and the check's `sub` indexes
   it. With no state array, a check is drawn unticked and is read-only.
   Drawn **in rectangles only** — a box in the trough colour, and when ticked
   a smaller box in the accent inside it — so it needs no `<path>` and costs
   the C5 nothing it does not already draw. Its label is left-aligned after
   the box, as a field's text is.
2. **A click on a check toggles it**: a **`WSK_NOTE_CHANGE`** with the new
   value, and its rows.
3. **Selection is a stack's**, not a widget's: a stack with `select` set
   keeps the index of its chosen item in `sel` (or `WSK_NONE`), in the
   tree — which is the caller's and writable. The chosen item is drawn in the
   stack's `selfill`. **A click on an item of a selecting stack selects it**:
   a **`WSK_NOTE_SELECT`** with the index, and the rows of the old choice and
   the new.
4. **Focus reaches buttons and checks.** Tab walks every **focusable**
   widget — field, button, check — in declaration order, depth first. A
   focused button or check is drawn with a **ring**: four thin rectangles in
   the ink colour, inset two pixels; `ENTER` on it is the CLICK (and toggles a
   check). A tap on a button still does not move focus (§5j rule 2 stands:
   the keyboard's keys are buttons).

### Profile

`WSK_NO_CHECK` drops the check kind; selection and the ring are part of the
toolkit (`WSK_NO_INPUT`). `WSK_MINIMAL` keeps none of them; `WSK_PANEL` all.

### Done criteria

1. Every earlier check and golden unchanged.
2. A check drawn unticked and ticked, at the bytes and at the pixels; read-only
   without state; refused by `WSK_MINIMAL` by name.
3. Toolkit: a click toggles a check (CHANGE, rows); a click on a list item of
   a selecting stack selects it (SELECT, both rows); a click on a plain
   stack's item selects nothing (the control).
4. Tab order across fields, buttons and checks, depth first; the ring drawn
   on the focused button and not on a field; ENTER on a focused button is a
   CLICK, on a focused check a toggle.
5. At the pixels: a toggle and a selection, repainted in their rows alone,
   equal a full redraw.
6. `edit.c` gains a check and a selecting list, in SDL and the browser.


### What it came to, 2026-11-12

Built the same evening; criteria 1–6 met. **457 checks** in `src/run.sh
--module` (433 before): 20 in the suite, 2 at the pixels, a profile control
and a module link; the browser check grew by 2. Every output of the commit
before — 27 files — byte-identical.

- **The check**, in rectangles only: `<path>` nowhere, so nothing the C5
  cannot draw — though the C5's profile refuses it by name, as a control.
  **Found by looking**: the first picture drew an unticked box in the trough
  colour alone, and on the scene it was all but invisible; no test could have
  said so. It now has a border in the ink, the trough inside, and the tick
  inside that.
- **Selection** is a stack's, in the caller's tree: a tap selects, the old
  choice's rows and the new one's repaint, and a stack that does not select
  is only clicked (the control).
- **Focus reaches buttons and checks**, with a ring of four thin rectangles;
  Enter on a focused button is its click and on a check its toggle. **This
  moved three checks of §5j on purpose** — they were written when Tab
  reached fields only, and now step over the Q and W buttons in their row;
  each was rewritten and says why.
- **At the pixels**, a toggle and a choice each repainted in the rows
  `wsk_feed` returned equal a full redraw.
- **`edit.c`** has a "Remember me" check and a list that keeps a choice; in
  headless Chrome a click ticked it (`change remember = 1`) and chose a row.

**§7's question**: the check is 508 bytes of the default. A small panel's
default build is now **10,540**, `WSK_PANEL`'s **8,404**, and `WSK_MINIMAL`'s
3,608 — 32 more than the iteration before, the root's new fields being set.


---

## 5n. Iteration 14 — table columns: the header decides

**Written 2026-11-12, before any code**, Matthew having said go and gone to
bed. `window-gap.md` §7 put `table`'s columns first of what Studio still
lacks: rows, selection and length were answered (§5e, §5m), and what was
missing is that a table's cells line up.

### The decision: columns belong to the header

Rows are separate trees (§5f), so each lays its cells out by itself, and
cells sized by their content would not line up. Two ways to make them:
measure every row and take each column's widest — which a sliced table
(§5e), holding only the rows in view, would answer differently as it
scrolled, so columns would jump — or **let the header decide**, which is
what a table is: the header's cells are sized by `size` and `weight` as any
row's are, and **every row that names the header takes each cell's
position and width from the header's cell of the same number.**

1. **`head` on a stack** names a tree in `nest` — the header. Every row
   (a `WSK_ROW` stack) inside that stack, at its first level, lays out its
   cells at the header's columns, measured across the row's own area. The
   header may be anywhere — above a scrolling body, typically, so that it
   does not scroll away.
2. **A row with more cells than the header has columns is refused**,
   `WSK_E_FIT`, naming the first cell without a column (D10).
3. **Cells read as a table**: a stack with `talign = WSK_START` draws its
   labels' and buttons' text from the start of the cell, not centred.
4. **A row is chosen as an item is**: a selecting body (§5m) draws its chosen
   row's backing in `selfill`.

Not here: sorting (a header cell's CLICK is the program's to act on), a
draggable column edge (a host's divider, `window-gap.md` §4), and cells
spanning columns.

### Done criteria

1. Every earlier check and golden unchanged.
2. Three rows under a header of a weighted, a fixed and a weighted column:
   every cell's rectangle, by hand, under its header cell — and the same
   rows without `head`, misaligned (the control).
3. The header above a scrolling body: scrolled, the cells still line up.
4. The refusal, beside its control.
5. Start-aligned text, by the bytes.
6. At the pixels: a table, a selected row, and a person looks.
7. `edit.c`'s list becomes a table — Name and Size, under a header — in SDL
   and the browser.


### What it came to, 2026-11-12 (overnight)

Built the same night; criteria 1–7 met. **472 checks** in `src/run.sh
--module` (457 before): 12 in the suite, 4 at the pixels. Every output of the
commit before — 28 files — byte-identical. Host checks and browser checks
pass.

- **Columns by hand**: a header of a weighted, a fixed and a weighted column
  over six rows — every cell under its header cell, at 0/202, 202/80,
  282/118 — and the **control**: the same rows without `head` lay their
  cells out by their own text, and the second cell lands at 72 in one row and
  8 in the next.
- **Scrolled**, row 1 at the top of the body, its cells still in their
  columns: the header is laid out across each row's own area, so a scroll
  moves rows and never columns.
- **Selection through a cell**: the toolkit now finds the deepest selecting
  stack under the finger, so a tap on any cell of a row chooses the row — a
  CLICK on the cell and a SELECT on the body. §5m's tests still pass on the
  same code.
- **At the pixels** (`table_chosen.ppm`): a file list, Name / Size / Date,
  alternate rows shaded, the fifth chosen by a tap on its size cell; the old
  choice and the new repainted in their rows equal a full redraw. A person
  should look.
- **`edit.c`'s list is a table** — a header that stays, a body that scrolls
  and chooses — in SDL and the browser; headless Chrome chose a row.

**§7's question**: a small panel's default build is 10,516, `WSK_PANEL`'s
8,520. **`WSK_MINIMAL` grew 88 bytes, to 3,720**: start-aligned text is in
every tier — a C5 readout of values in columns can use it — and the root sets
three more fields. Measured and recorded, not hidden; if the C5 ever needs
those bytes, `talign` is the one to put behind a switch.

**Not built**: sorting (a header click is the program's to act on), a
draggable column edge (a host divider), cells spanning columns.


---

## 5o. Iteration 15 — a memo: many lines, edited

**Written 2026-11-14, before any code.** Matthew: *"which ever order you
feel is best"* — so `memo` before shapes: it is Studio's (7 sites,
`window-gap.md` §7), it is §5j's machinery with lines, and it needs no board.

### The rules

1. **`WSK_MEMO`** is a field of many lines: the same caller-owned
   `wsk_buf_t` (§5j), the lines separated by `\n`. A memo with no buffer is
   read-only and shows its inline text as one line.
2. **The view.** Lines are a font and a quarter apart. The buffer gains
   **`top`**, the first line shown — caller memory, as the rest of the buffer
   is — so a memo scrolls where it was left and moves only as far as it must
   to keep the caret in sight. Drawing never writes it: a `top` that would
   hide the caret, or run past the end, is drawn as the nearest one that
   would not. **Long lines are not wrapped**: every line is shown from the
   same column, chosen as a field chooses its own (§5j) so the caret's column
   is in sight — a code editor's behaviour, and soft wrap is a design of its
   own, left until something needs it.
3. **Keys.** `ENTER` inserts a line break (it is not a notice in a memo);
   `UP` and `DOWN` move a line, keeping the column where the line is long
   enough; `HOME` and `END` go to the start and end of the caret's line; the
   rest are §5j's. A tap puts the caret at the line and column under it.
4. **What the window cannot draw** is still refused (§2.4): a memo's buffer
   holds 32..126 and `\n`, and nothing else.
5. **Rows**: an edit repaints the memo's rectangle.

### Profile

`WSK_NO_MEMO`, in `WSK_MINIMAL`; `WSK_PANEL` keeps it — a note on a touch
panel is editing, not prose layout.

### Done criteria

1. Every earlier check and golden unchanged.
2. Typing across lines, Enter, Up and Down keeping the column (and clamping
   on a short line), Home and End within a line, Backspace joining two lines
   — by scripted events, the buffer checked.
3. The view: `top` follows the caret down and up; a stale `top` is drawn
   as the nearest that shows the caret, and not written.
4. A tap puts the caret at the line and column under it.
5. A buffer holding a character the window cannot draw is refused.
6. At the pixels: a keystroke's repaint equals a full redraw.
7. `edit.c`'s Note becomes a memo, in SDL and in the browser.


### What it came to, 2026-11-14

Built the same day; criteria 1–7 met. **495 checks** in `src/run.sh
--module` (472 before): 18 in the suite, 2 at the pixels, a profile control,
a module link, and a new step that builds **every profile and switch**
under `-Werror`. Every output of the commit before — 30 files —
byte-identical. Host checks, web checks and browser checks pass.

- **Editing many lines**, by scripted events: Enter breaks a line and is a
  TEXT notice, not ENTER; Up and Down keep the column and clamp on a short
  line; Home and End are the line's; Backspace at a line's start joins it to
  the one above; a tap lands on the line and column under it.
- **The view**: eight lines in a memo of five, the caret on the last — lines
  4..8 drawn, and the buffer's stale `top` of 0 left as it was; five lines up
  the toolkit writes `top` = 2 and one line down leaves it there.
- **At the pixels** (`memo.ppm`): three lines typed, a line broken, the caret
  moved up and a character put in — each keystroke repainted in its rows
  equal to a full redraw. Over HTTP, two lines typed into `edit.c`'s Note come
  back as two `<text>` lines.

**Found on the way, and not the memo's**: building every switch found two
combinations broken since earlier iterations — `-DWSK_NO_FIELD` since §5m
(the toggle sat in the field-only block) and `-DWSK_NO_SCROLL` (a rectangle
the compiler could not prove was set). Neither tier used either, so nothing
had compiled them. Both fixed, and **`src/run.sh` now builds all thirteen
profiles and switches every run**, so a combination cannot break unseen
again.

**§7's question**: the memo is **668 bytes** of the default, measured by
building without it (a small panel is 11,272 in all, `WSK_PANEL` 9,196);
`WSK_MINIMAL` did not move, 3,720.

**Not built**: soft wrap of long lines (a design of its own); the wheel over
a memo; selecting a range of text, and so the clipboard, which is also the
host's.


---

## 5p. Iteration 16 — a tree is depths over a flat list

**Written 2026-11-14, before any code**, after reading how gBASIC Studio's
window says `tree` (Studio `94b36e3`, `lib/studio_shell_qt.bas`, the browser
pane): *"A TREE that shows a list ... The shape comes from a DEPTH COLUMN that
is not drawn ... over a FLAT list, which is exactly what a program owning its
own expansion hands over."* And: *"STUDIO OWNS EXPANSION AND THE WIDGET DOES
NOT, which is not a preference"* — gBASIC measured that a widget owning
expansion makes the program's row indices and the widget's disagree after a
collapse. The disclosure glyphs are characters in the row; clicking the row
toggles it, in the program.

So whisker's tree is what Studio asks of one, and no more:

1. **A widget has a `depth`** — a byte, in the struct's padding, so a widget
   is still 64. **A stack has an `indent`**: pixels a level. A widget at
   depth *d* in a stack with an indent is laid out *d* × `indent` in from the
   start, and narrower by as much. A stack with no indent lays out as ever.
2. **In a table** (§5n) a row's depth indents **its first cell only**, so the
   other columns stay under the header.
3. **Expansion is the program's.** It hands over the visible rows; a click
   on one is the CLICK and SELECT it already is (§5m), and the program
   rebuilds the rows. Length is `wsk_slice` (§5e).

**Found by reading, and recorded, not built**: Studio's disclosure glyphs,
`▾` and `▸`, are not ASCII, and whisker refuses them (§2.4: `/w0` draws
32..126). A browser host could draw them. That is D21's runtime half — a host
that has more saying so — and wants its own design before any host is
trusted to draw what `/w0` cannot. A whisker program writes `+` and `-`.

### Done criteria

1. Every earlier check and golden unchanged; a stack with no indent and
   widgets with no depth lay out as before.
2. A list at depths 0, 1, 2, 1, 0: every rectangle by hand.
3. A table whose rows have depths: the first cell indented, the rest under
   the header.
4. A program that owns expansion: a click toggles a node, the rows are
   rebuilt, and what is shown is what the program handed over.
5. At the pixels, a tree a person can look at; `edit.c` gains one — a
   folder tree — in SDL and the browser.


### What it came to, 2026-11-14

Built the same day; criteria 1–5 met. **507 checks** in `src/run.sh
--module` (496 before): 11 in the suite. Every output of the commit before —
31 files — byte-identical: no indent, no depth, no change.

- **A list at depths 0, 1, 2, 1, 0** under an indent of 16: in by 0, 16, 32,
  16, 0 and narrower by as much — and the control: no indent, no change.
- **In a table, the first cell only — and found by its test**: the first
  version indented the *row* in its body as well as the row's first cell, so
  the cell moved twice and the header's columns, laid across the shifted
  row, moved with it. A body that has a header now never indents its rows;
  the check asserts the row itself stays at 0.
- **Expansion is the program's**, tested as Studio does it: a model the test
  owns, taps through the toolkit, SELECT notices on which the program opens
  or closes a node and hands the rows over again. Closing `docs` hides
  `old` and `gtk.md` with it while `old` stays open in the model — which is
  exactly gBASIC's point: the shape is the program's, the rows are what it
  shows.
- **`edit.c`'s table is a file tree**: folders open and close on a tap, files
  indented under them, the Size column still under its header. Headless
  Chrome opened `docs`.

**§7's question**: indentation is a few lines in the column layout every tier
shares, so `WSK_MINIMAL` grew 72 bytes, to 3,792 — a C5 readout of nested
values can use it. Default 11,472, `WSK_PANEL` 9,336.

**Recorded, not built**: Studio's `▾` / `▸` are not ASCII and `/w0` cannot
draw them; whisker refuses them by name. A browser could. That is D21's
runtime half, wanting its own design.


---

**Found in use, 2026-11-14**: a folder clicked a second time, while its row
was still the chosen one, did not close — Matthew, in the desktop window.
`edit.c` opened and closed folders on **SELECT**, and a click on the row
already chosen selects nothing new, so no notice came. A toggle belongs on
**CLICK**, which every click is; SELECT says the choice moved. The toolkit
was right and the program asked it the wrong question; `host/web/test.py`
now clicks a folder twice, and fails on the old program.

## 5q. A world: a view onto a space larger than the screen — designed, not built

**Written 2026-11-14, design only**, at Matthew's asking: *"a container that
can window its physical size over a larger virtual size and zoom in/out.
Inside would be any other kinds of widgets"*, with **fixed, continuous or
toroidal** space. Name: **world** (Matthew). Pinch-to-zoom **later**.

### Who it is for, and what each asks

- **Games** — sprites that move every frame, overlapping; a toroidal field.
- **Flow charts, large diagrams** — a big fixed space, panned and zoomed.
- **Large images** — which `/w0` cannot draw at all (it has no `<image>`);
  a browser host could. D21's runtime half again: a host that has more.
- **Matthew's own: a virtual conference in gBASIC.** Each attendee an avatar
  walking a floor plan; posters (poster sessions) on the walls; nearby
  avatars visible, and **text between people shown above them, shrinking and
  fading with distance**, so that a virtual conference keeps the
  serendipity and exploration of a real one. Three requirements come from it
  and shape everything below:
  1. **A point on the floor means something** — click where to walk — so
     whisker must turn a screen point into a *world* position, not only into
     a widget.
  2. **Every placed thing has its own scale and its own fade.** The program
     decides how far is how small and how faint — that is the application's
     policy, not whisker's — and whisker draws what it is told.
  3. **A poster is a whole panel** — title, abstract, author, a stack of
     widgets — and it must zoom as one: sizes, padding, gaps and fonts.

### The model

1. **A world is a stack whose children are placed, not stacked.** `layout =
   WSK_PLACE` on a tree; its `item` array is the widgets, any kind,
   **including stacks** (a poster). They may **overlap**: array order is
   drawing order, later on top, and `hit` asks the topmost first — the first
   container in whisker where that is true.
2. **Places live beside the tree, in the caller's memory**, as buffers and
   state do (§5j, §5m): `place[i] = { int32 x, y; short w, h; scale; fade }`.
   A game moves a sprite by writing two numbers; whisker never writes a
   widget. **32-bit** world positions — a continuous world outgrows a short
   (§5e found the 32,767 wall once already) — converted to screen positions
   only for what is in view.
3. **The view is the tree's**, as `scroll` is: `vx, vy` (32-bit, the world
   point at the view's top left) and `zoom` (fixed point, 256 = 1:1; a module
   has no floating point and no 64-bit division). A child's screen rectangle is
   its place, less the view, times the zoom, times its own scale.
4. **Topology**, `world` = one of three:
   - **`WSK_BOUNDED`** — a fixed size; the view may not leave it. Out of range
     is **refused** (D11), and the toolkit clamps a drag, as it does a scroll.
   - **`WSK_OPEN`** — no edges.
   - **`WSK_TORUS`** — a fixed size that wraps both ways: positions are taken
     modulo the size, the view wraps, a thing straddling the seam is drawn
     **twice** (up to four times at a corner), and `hit` wraps with it.
5. **Everything inside scales.** A placed widget's rectangle, and — for a
   stack inside — its padding, gap and font, by the zoom times its own scale.
   RV-9 draws text at any size, so a font scaled is a font drawn.
6. **Fade is a colour, not an opacity.** `/w0` has no opacity (it is in
   *What whisker must never require*), so `fade` blends a widget's ink and
   fill toward the world's background by that fraction. On `/w0` it looks
   like fading; a host that has opacity could do it properly (D21).
7. **The view clips** — both axes, as a nested scrolling pane already does
   (§5f) — and only what is in view is emitted, so a conference hall of a
   thousand avatars costs the document only the dozen nearby. Text is whole
   or not drawn at the view's edge (D12).
8. **Screen to world**: `wsk_world_at(tree, x, y, &wx, &wy)` — the inverse
   of rule 3, toroidal wrap included — so a click on bare floor is a place to
   walk to.

### The toolkit (§5i), later than the drawing

A drag on bare floor pans; the wheel zooms about the pointer (zoom anchored
at a point, the view's centre being one such point); pinch is later, needing
two fingers, which the piano showed the panel reports well. A moved item
repaints its old rows and its new; a pan or a zoom repaints the view.

### On each tier (D21)

- **Desktop and browser**: all of it, smoothly; a browser host could zoom
  with an SVG transform instead of whisker's arithmetic.
- **The P4**: a moving sprite is cheap (its own rows); a pan or zoom of a
  full-screen view is the ~200 ms §5e measured — so a game there moves its
  sprites under a still view, or keeps its view small.
- **The C5**: none of it (`WSK_NO_WORLD`, in `WSK_MINIMAL`).

### Done criteria, for when it is built

1. Every earlier output unchanged.
2. Placement, view and zoom: rectangles by hand, at 1:1, zoomed in and out.
3. Overlap: draw order and hit order, with the topmost answering.
4. Each topology: bounded refusing a view off its edge; open far from the
   origin (past 32,767); a torus drawing a seam-straddler twice and hitting
   both halves.
5. Scale and fade per item: a label's font scaled, its ink blended — by the
   bytes and at the pixels.
6. A poster — a stack inside — zoomed as one.
7. `wsk_world_at`, toroidal wrap included.
8. A demo: a small toroidal game on the P4, and a conference floor in the
   browser — avatars walking, speech above them fading with distance.

### Step 1, written before its code (2026-11-15): placing, viewing, zooming

Built overnight under Matthew's "whatever else you can do", in steps so
each lands whole. **Step 1 is the drawing and the hit**; the torus, posters
and fade are step 2, the toolkit's pan and zoom and the demos step 3.

- `overflow = WSK_WORLD` makes a tree a world (the field that already
  chooses scroll and wrap, which also change how a stack lays out).
- `wsk_place_t { int x, y; short w, h; short scale; unsigned char fade; }`,
  one per item, `place` on the tree — **the caller's, writable** (a game
  moves a sprite by writing x and y). `scale` 256 is 1:1, as `zoom` is.
- The view: `vx`, `vy` (`int`) and `zoom` (`short`, 256 = 1:1) on the
  tree; `wspace` = `WSK_OPEN` or `WSK_BOUNDED` with `ww`, `wh`.
- An item's rectangle: its place less the view, times the zoom, from the
  area's corner; its size times the zoom times its scale. 64-bit products,
  shifted, never divided (the module rules); one too far away to be a
  coordinate is put wholly outside the area, so nothing far off can wrap a
  `short` onto the screen (§5e's lesson).
- **Clipped both ways** to the area — a box cut, text whole or not drawn,
  as a scrolling pane does along its axis; a host that clips is given a
  clip (§5r).
- **Text scales with the item**: a world draws in its font times the zoom,
  and an item whose own scale is not 1:1 in that times its scale, in a
  `<g font-size>` of its own. Its pad scales with it.
- **Overlap**: drawn in array order, **hit topmost first** — the reverse.
- **`wsk_world_at`**: a point on the screen to a point in the world, for a
  click on bare floor.
- **Refused**: no `place`, a zoom or scale ≤ 0, a bounded view leaving its
  world (`WSK_E_SCROLL`, as a scroll past its end is), and — in this step
  — **a stack inside a world** (`WSK_E_KIND`): unscaled, a poster would
  overflow its own rectangle at any zoom below 1:1, and refusing it until
  step 2 scales it is the honest answer.
- **`WSK_NO_WORLD`**, set by `WSK_PANEL` and `WSK_MINIMAL` for now — the P4
  game can claim it when it exists.

### What step 1 came to, 2026-11-15

**823 checks** (793 before): 27 in the suite, 2 at the pixels, the
`-DWSK_NO_WORLD` link; **23** profiles and switches build. Every earlier
output — 39 files — byte-identical.

- **As written, with one consequence of the build**: an item is drawn
  through a copy of the world holding it alone, its font and pad scaled —
  so every drawing function scales it without knowing, and the widget is
  the same widget, so focus, a held button and a field's buffer still find
  it. Copies are nesting's (`wsk__tcopy`), so **`WSK_NO_NEST` implies
  `WSK_NO_WORLD`** — a world's posters will be stacks anyway.
- In the suite: places at 1:1, the view moved (an item cut to 60 wide at
  the edge, its text not whole and not drawn — and drawn, the control, once
  moved wholly in), zoom 2 and ½, an item's own scale 2 with a
  `<g font-size="32">` of its own and its neighbour without; drawn in array
  order, **hit topmost first** — where Ann and Bo overlap, Bo, and a click
  there is Bo's; an open world **two billion units out**, with an item two
  billion away nowhere rather than wrapped onto the screen;
  `wsk_world_at` back to 32-bit world points, zoomed; a bounded view at 680
  of 1,000 inside and at 681 refused (`WSK_E_SCROLL`); zoom 0, scale 0 and a
  stack inside refused by name; for a host that clips, a clip, and the
  half-out label drawn for it to cut.
- **At the pixels through RV-9's rasteriser**: two buttons saying "Hello"
  under a zoom of 1.5, one at its own scale 2 — 90 x 30 and 180 x 60 in
  their fills, and the word **57 px wide at 24 px and 115 at 48**: twice,
  within a tenth. Looked at.

**§7's question**: the world is **1,156 bytes** in the default (16,388 for
a small panel); `WSK_PANEL` 10,348 and `WSK_MINIMAL` 3,792 — **4 bytes
each**, the check that refuses a world by name there, which is what a
reduced build owes (§7).

**Step 2**, named: the torus (seam-straddlers drawn twice, hit and
`wsk_world_at` wrapping), posters (a stack inside, its sizes, padding, gap
and font scaled as one — refused until then), and fade. **Step 3**: the
toolkit's pan and zoom, and the demos.

### Step 2, written before its code (2026-11-15): the torus and fade — and why not posters yet

**Posters are not in this step, and the reason is the code, not the
time.** Scaling a stack inside a world means every measurement of it —
a widget's `size`, a stack's `pad` and `gap`, a text's width, a button's
default 64 rows, a wrap's lines — multiplied by one factor at every depth.
Those measurements read the caller's nested trees directly (`wsk__nat_on`
measures `nest[sub]`, not a copy), so the factor has to be threaded through
the measuring functions themselves: a change to the core of layout, every
profile's, which deserves Matthew's eye before it is made rather than after.
**Proposed for step 2b**: the factor on the tree that carries `nest` (the
`r` every measurement already takes), applied where each measurement
returns, 256 for every tree that is not inside a world — so the arithmetic
is one multiply-and-shift that 1:1 leaves byte-identical.

**The torus** (§5q rule 4): `wspace = WSK_TORUS`, with `ww` and `wh`.

1. An item's place is taken modulo the world from the view: its offset
   from `vx` wrapped into `[0, ww)`, likewise down. That is its rectangle —
   `wsk_rect` answers one.
2. **An item across the seam is drawn twice** — also at its offset less
   `ww` — and at a corner four times; each copy is cut by the view as any
   item is. Hit tries every copy, topmost item first.
3. `wsk_world_at` wraps too: its answer is in `[0, ww) x [0, wh)`.
4. The view may be anywhere (it wraps), but **not larger than the world**
   — a view seeing an item twice side by side is two worlds — so a view
   wider or taller than the world is refused, `WSK_E_FIT`.

**Fade** (§5q rule 6): `place.fade`, 0..255, blends an item's colours
toward the world's background by that fraction — its fill and ink, and the
inherited ones (the window's ink, accent and trough) — because `/w0` has
no opacity. 0 changes nothing, byte for byte; 255 is the background. A
field's caret and selection inside a faded item are not faded (named).

Done when: wrapping both ways, a straddler drawn twice and four times and
hit on each copy, `wsk_world_at` wrapping, the view-size refusal; fade at
0 byte-identical, at 128 halfway — by the bytes and at the pixels.

### What step 2 came to, 2026-11-15

**840 checks** (823 before): 15 in the suite, 2 at the pixels. Every
earlier output — 40 files — byte-identical.

- **One thing the picture taught, about tori and not about code**: offsets
  are taken from the view, so an item is seen at both edges of a view only
  when it is **wider than what the world has over the view** (`ww` less the
  view's width). The first picture's check expected an item at a 360-wide
  world's seam to show at both edges of a 320-wide view at 0 — it cannot;
  the picture showed one piece, correctly, and the check was rewritten to a
  view where it must show twice (10 px at each edge, every pixel).
- In the suite: an item wrapped from the view's far side to a copy cut at
  the left edge, and hit there; seen from the other side of the seam,
  whole; at a corner, a copy a world back both ways; in a world barely
  bigger than its view, an item across both seams drawn **four times** and
  hit on each (the middle, bare, the control); `wsk_world_at` wrapping
  450 to 50; a view at -1000 accepted, and one zoomed out to see more than
  the world refused (`WSK_E_FIT`).
- **Fade by the bytes**: at 0 the fill exactly; at 128 each channel
  `(c x 127 + bg x 129) >> 8` — `#808080` over `#102030` is `#474f57`, and
  the inherited white text `#868e96`; at 255 the background. My first
  expectations were hand arithmetic, and wrong; the printed document was
  right to the bit, and the checks now say how it is computed.
- **At the pixels**: the faded fill, every pixel, the blended colour in
  RGB565; the seam's two 10-px pieces, every pixel, and nothing between.

**§7's question**: the world is now **1,848 bytes** in the default (17,080
for a small panel: the torus and fade +692 — fade is asked by every box and
label, a branch on a byte that is 0 outside a world); the board tiers
unchanged.

**Left, named**: posters (step 2b, above — a scale through layout, for
Matthew's eye first), and the toolkit's pan and zoom with the demos
(step 3).

### Step 3, written before its code (2026-11-15): pan, zoom, and a floor to walk

1. **A drag pans** a world — the deepest under the press, found as a drag
   finds a scrolling stack — once it passes the slop either way, and so it
   is not a click (as a scroll's drag is not). The view moves with the
   pointer: `vx` back by the pointer's travel over the zoom.
2. **The wheel zooms about the pointer**: the world point under it stays
   under it. A notch of the wheel (40 px on SDL) is about 16 %; the zoom is
   kept between 1/16 and 16.
3. **Kept inside, never refused**, as a drag's scroll is clamped: a bounded
   view stays in its world, a torus's view wraps (its `vx` kept in
   `[0, ww)` so it cannot run off an `int`), and neither is zoomed out past
   seeing the whole world.
4. **`WSK_NOTE_VIEW`** on each change — the world, and its zoom — with the
   world's rows to repaint.
5. **The demo, `host/linux/floor.c`** (`run.sh --floor`, either host): a
   conference floor. People are buttons with names, walking where a click
   on bare floor sends them; posters are buttons on the walls; what people
   say is shown above them, **scaled and faded by its distance from you** —
   the program's policy, whisker drawing what it is told. Drag to look
   around, wheel to zoom.

### What step 3 came to, 2026-11-15

**855 checks** (840 before): 15 in the suite. Every earlier output — 41
files — byte-identical. In headless Chrome, **5** more (`floor.mjs`).

- **Added while building the demo, because the demo needed it**: a click on
  bare floor has to reach the program, and in a world that is the root
  nothing is hit, so nothing was said. Now **CLICK with item −1, in the
  world** — a nested world's own widget already answers for its floor, as a
  stack answers for its padding. And **`wsk_world_point(root, x, y, &world,
  &wx, &wy)`** finds the deepest world under a screen point at any depth and
  the world point there — `wsk_world_at` needs a laid-out tree, which a
  program does not hold for a nested world.
- In the suite: a press moved 10 (inside the slop) pans nothing; dragged
  40 left and 30 up, the view moves 40 right and 30 down and VIEW names the
  world; dragged far, a bounded view stops at its edge; the release after a
  drag is no click, and a press and release on an item is (the control). A
  wheel notch zooms by 40/256 **keeping the world point under the pointer
  within a pixel**; zoomed out, it stops where the whole 1,000 x 800 world
  fits — 82/256 — and past that says nothing; a torus's view wraps as it is
  dragged.
- **The demo, `host/linux/floor.c`**, on both hosts: ten people wandering a
  2,400 x 1,400 floor, six posters on the wall, speech over each person
  scaled down to 3/8 and faded up to 210/255 by distance from you. In
  Chrome: a click meets a person; a click on bare floor walks you to world
  696,194; a real wheel zooms to 356/256; a real drag pans and is not a
  walk. Looked at, three times: the first picture showed the posters run
  together (300 wide at a scale of 320/256 is 375, spaced 370) and the
  status line cut at a label's 31 characters — both the demo's, both fixed.
  The SDL window opens it too, a frame in 3–4 ms.
- **`WSK_NO_SCROLL` implies `WSK_NO_WORLD`** now too: a world pans through
  the scroll drag's machinery (the every-switch build found it).

**§7's question**: pan and zoom live in the toolkit; the world as drawn is
still 1,848 bytes in the default, and the board tiers unchanged.

**What is left of §5q**: ~~posters~~ (step 2b, below, 2026-11-15), pinch,
and the P4 game.

### Step 4, written before its code (2026-11-15): what touches what

Matthew: *"we still need things like collision detection."* What whisker
knows that a program would otherwise compute again is **where things are
in the world** — places, sizes, each item's scale, and a torus's wrap. So
whisker answers the question; **what a collision does is the program's**,
as colours and fades are.

1. **`wsk_world_in(world, x, y, w, h, out, max)`**: the items whose world
   rectangles (place, size times its own scale) overlap that rectangle of
   the world, topmost first, wrapping on a torus. Returns how many; the
   first `max` are written to `out`.
2. **`wsk_world_overlaps(world, i, out, max)`**: the same for item i's own
   rectangle, i itself left out — "what am I touching".
3. Rectangles, because that is what a placed item is; a program wanting
   circles or pixels asks this first and refines. Linear in the items: a
   floor of a thousand people is a thousand comparisons, which on a desktop
   is nothing and is the program's to index if it ever is not.
4. The floor demo: you stop at whoever you walk into and meet them, and
   no one walks through a poster.

**What it came to**: 9 checks — overlap and its symmetry, an item's own
scale counted, edges that only meet not overlapping, topmost first and
`max` respected, and a torus: an item at 390..440 of a 400-wide world
touching one at 20 across the seam, and the same places in an open world
not (the control). Wrapped in 32 bits: a first draft took a 64-bit `%`,
which a module may not. In Chrome, walking toward the floor just under a
poster stops you at y 149 — the next step, to 139, would touch it — and
the program says *You reach "Damage, banded"*. (The check first failed for
the demo's own reason: it printed the bump without flushing.)

### Step 5, written before its code (2026-11-15): a view that follows

Matthew: an RTS wants a view the player pans; the conference wants it to
follow your avatar. **Following is the program's decision, the arithmetic
whisker's** — so a call, not a mode:

    wsk_world_follow(root, "floor", item, margin, ease, &y0, &y1)

1. `root` and the world's id or path (0 for a root that is itself the
   world), so a program need not hold a laid-out tree.
2. **`margin`**, 0..50: the item is kept at least that percentage of the
   view from every edge; the view moves only when it would come closer. 50
   keeps it centred; 0 moves only when it would leave the view. A margin is
   what lets most steps repaint only the item's own rows — a pan repaints
   the whole view, about 200 ms on the P4.
3. **`ease`**, 1..256: how much of the way to go this call, 256 all of it;
   less glides, a call per frame. At least one unit, so it always arrives.
4. Kept inside as every view change is: bounded clamped, a torus wrapped —
   and on a torus the item is followed the short way round the seam.
5. Returns whether the view moved, with the rows to repaint. No notice: the
   program asked. What a drag or a key does while following — stop, look
   around, carry on — is the program's (it hears VIEW).
6. The floor demo follows you with a margin of 30 and an ease of 64, stops
   following when you drag or use the arrows, and starts again when you
   walk or click yourself.

**What it came to**: as written. 11 checks — still within the margin, no
move; past it, the view moves just enough (66); centred at 50; a quarter
of the way at ease 64, and arriving exactly when called each frame; a
bounded view stopping at its corner; zoomed 2, centred in a view half as
wide; on a torus, 10 on across the seam rather than 850 back; a nested
world by id repainting only its own rows; a non-world refused. In Chrome,
walking toward the right edge leaves you at x 646 — exactly 4 + 1016 −
304 − 70, the margin's edge — where unfollowed you would be off the
screen; a drag then says `follow off`. **906 checks**; every earlier
output byte-identical (41 files).

### An independent read, and what it found (2026-11-15)

The night's `whisker.h` diff was read by a second agent given the code and
not my conclusions. It found eight things; three it ran to confirm. Fixed,
each with a check that fails on the header before the fix (10 of 11; the
11th is a control) — **866 checks**:

- **A torus's button pressed through its wrapped copy** was laid out as
  its first copy, off the screen: the held button never repainted pressed.
  Hit now lays out the copy that was hit.
- **A world item bigger than a short can say, zoomed in**, was put
  "nowhere" or cut short: a 2,000-unit floor at zoom 16 stopped being hit.
  Rectangles are now cut to ±16,000 in 64 bits before narrowing.
- **Two small fixed panes** could be given a negative size by a 1-px drag
  (the pair's total under two clamps); now a drag with no room moves nothing.
- **Zoom limits**: a bounded world of size 0 divided by 0 (now refused);
  the smallest zoom could overflow a `short` (now capped); the wheel's
  anchor point drifted when that limit bound (now computed at the zoom it
  will be); a wheel event of 0 zoomed (now nothing).
- **A field in a world** placed its caret by the unscaled font — taps
  landing a column off at zoom 2. **Refused by name** until the toolkit
  places it at the item's scale.
- **UTF-8**: overlong 3-byte forms, surrogates and code points past
  U+10FFFF are now refused, as `/w0`'s rule always claimed; a selection
  ending inside a character is refused as the caret is.

**Not fixed, named**: colours a widget sets itself on a field, memo or
check are not faded (only boxes and labels are); and menu keys reach only
a menu's top-level buttons.

### Step 2b, written before its code (2026-11-15): posters

Matthew approved it in principle: *"everything in the world should zoom
in/out together but that doesn't mean some things cannot change physical
size independently within it."* A poster is a stack placed in a world — a
title, an abstract wrapping, an author, a button — and it zooms as one, at
the world's zoom times its own scale.

1. **The factor rides on the copies**, never on the caller's trees: `wz`,
   whisker's, 0 everywhere outside a world (and so **every earlier output
   byte-identical**, since 0 multiplies nothing), set in the copy of a
   stack placed in a world to `zoom x scale / 256`, and inherited by every
   copy beneath it.
2. **A copy laid out at a factor has its own lengths scaled** — font, pad,
   gap, line gap, `cross_max`, indent — so every drawing function draws it
   scaled without knowing, as a world's one-item copies already do.
3. **Measurement scales what it reads raw**: a widget's `size`, a caller's
   `sizes[]`, a button's default 64 rows, and the caller's nested trees,
   which measurement reads directly (`wsk__nat_on`) — those through a
   scaled copy, out of line so only a poster pays its stack. A label's
   extent is **not band-rounded** at a factor: rounding up to 8 rows does
   not shrink with the zoom, and a column of labels would stop fitting as
   the view zoomed out.
4. **Fit is checked at 1:1.** A poster must fit its place's `w` x `h` as
   declared — `wsk_check` lays it out at factor 256 there, whatever the
   view. At any other factor rounding may push a pixel past the end, so
   nothing is refused for fit there: **the poster's rectangle cuts it**, as
   the world's view does (both are added to the clip of what it holds).
   A world's zoom must never be what makes a document fail.
5. **Hit descends** into a poster, so its buttons are buttons; a held one
   repaints its own scaled rows. **Fade** reaches what a poster holds.
6. **Refused inside a poster, by name**: an editing field, memo or source
   (as in a world), until the toolkit places a caret at a scale. Named and
   not refused: a divider dragged inside a poster writes screen pixels into
   `sizes`, which are read as poster pixels — a poster is not a workspace.

Done when: a poster at zoom 1, ½, 2 and with its own scale lays out in
proportion (by the rectangles); 1:1 fit refused and the control accepted;
an off-scale overflow cut, not refused; a button in a poster hit and held;
a wrapping abstract reflowing smaller; fade inside; every earlier output
byte-identical; a picture; and the floor demo's posters become posters.

**What it came to**: as written. **932 checks** (906 before): 26 in the
suite, 3 at the pixels. Every earlier output — 41 files — byte-identical.

- In the suite: a 68-row poster in an 80-row place drawn at zoom 1, 2 and
  ½ and at its own scale 2, its button exactly 92 x 32, 184 x 64, 46 x 16 and
  184 x 64; hit descending to that button at 1:1 and zoomed, its padding
  answering as the poster, bare floor as nothing; pressed and released
  through the toolkit, held and repainting its own scaled rows; an 88-row
  poster refused WSK_E_FIT naming its button, **at 1:1, zoomed 2 and at 0.3
  alike**; cut by the view; faded inside (fill and accent, each by the same
  formula as step 2); a field inside refused by name. A wrapped abstract
  breaks into **the same four lines** at 1, 2 and ½.
- **At the pixels** (`posters.ppm`, looked at): one design twice, the second
  at its own scale 0.75 — the button 138 and 104 wide, its area about 0.56
  of the first's, the abstract breaking in the same places.
- **The floor demo** has real posters — title, wrapping abstract, a Visit
  button — and in Chrome a click on Visit says *You visit "Tiny GUIs on
  RISC-V".* while a click on the abstract is the poster's.
- **Found on the way, and not whisker's**: zoomed out to the whole floor,
  the document came to over 4 KB, and the desktop window — RV-9's
  `drv_svgwin.c`, `SRC_MAX` 4,096 — **dropped every frame**, correctly and
  with a warning. It was 3,571 bytes before posters, so close already. The
  answer is the one §2.3 always gave: the program draws **a frame in parts**,
  halves on 8-row bands, each a whole document of what crosses its rows,
  trying one document first (`WSK_E_BUDGET` refuses before a byte is
  written). Zoomed right out it is 1,771 + 3,452 bytes; in Chrome all ten
  people are on the canvas.

**§7's question**: the world is **2,716 bytes** in the default (1,912
before: posters +804 — the factor through measurement, the checks at 1:1,
the hit's descent). The board tiers lose 52 bytes, from measuring a
stack out of line.

**Named, not done**: a divider dragged inside a poster writes screen
pixels; a world inside a poster is refused (`WSK_E_KIND`); a field in one
waits with a world's.

### Step 6, written before its code (2026-11-15): moving an item, and bringing it to the front

Matthew chose it next. Today a drag anywhere on a world pans it; a program
that wants a token, a card or a poster moved by hand has nothing to say
so with, and **array order is the only z order** — and the arrays may be
`static const`, so whisker cannot reorder them.

1. **`place.move`**, a byte in the struct's padding (its size is
   unchanged): 0, a drag on the item pans the world as today; 1, a drag
   **moves the item**. Per item, because a floor's people walk by program
   and its posters are arranged by hand.
2. Once past the slop, the item's place is where it started plus the
   pointer's travel in world units (`d x 256 / zoom`, from the press, so it
   cannot drift); **bounded, kept inside** the world; **a torus wraps** it.
   The caller's `place` is written, as `vx` is by a pan. **`WSK_NOTE_MOVE`**,
   the world and the item; the rows of where it was and where it is to
   repaint (a torus's whole view, since its copies may be anywhere). The
   release after a move is not a click. What a move *means* — snapping,
   refusing an overlap, telling a server — is the program's: it hears MOVE
   and may write the place back.
3. **`short *order`** on the world, the caller's and writable: the drawing
   order, bottom first, each item exactly once (or refused, `WSK_E_KIND`).
   0 is array order, byte for byte. Drawing, hit (topmost first) and
   `wsk_world_in` follow it.
4. **`wsk_world_raise(world, i)`**: item i to the top of `order`. And the
   toolkit raises a movable item when it is pressed, if the world has an
   order — **`WSK_NOTE_RAISE`**, so a program can keep its own layering
   (the floor keeps people above posters by raising them back).
5. A press on a button inside a movable poster is the button's if it is
   released where it was, and the poster's move if it is dragged.

Done when: a movable item dragged by the bytes at zoom 1 and 2, clamped in
a bounded world and wrapped on a torus, a fixed one still panning (the
control); MOVE and RAISE heard, no click after a move, a click without
one; `order` drawn, hit and asked in its order, a bad one refused, none
byte-identical; and the floor's posters arranged by hand in Chrome.

**What it came to**: as written. **950 checks** (932 before): 18 in the
suite; every earlier output — 42 files — byte-identical.

- In the suite: an order of 0, 1, 2 drawing what array order draws, byte
  for byte; order 1, 0, 2 drawing, hitting and `wsk_world_in` naming a
  above b; an order with b twice refused naming a; raise moving a to the
  top and then answering 0. Through the toolkit: a press on a movable item
  is RAISE with its rows; dragged 40, 30 it is MOVE at 140,130 with the
  view unpanned and the rows of both places; released, no click; pressed
  and released, a click (the control); kept inside a bounded world; zoomed
  2, half the travel; on a torus wrapped from 260 to 20; and a drag on an
  item that may not move still pans (the control).
- **The floor**: posters may be moved; the program answers RAISE by raising
  every person and their words back above the posters. In Chrome a poster
  dragged 150 right over its neighbour says `raise p0` and `move p0 to
  270,20`, the floor does not pan, and a click where the two overlap is
  the dragged poster's Visit, not the neighbour's. Looked at: it covers the
  neighbour's left part.

**§7's question**: the world is **2,900 bytes** in the default (+184); the
board tiers unchanged.

**Afterwards, Matthew**: *"The posters drag... even over an avatar... but
then the avatars cannot go into them."* The floor's two rules disagreed:
a walk stopped at a poster and a move did not stop at a person. Fixed in
the program, which is where step 6 put the meaning of a move: on MOVE it
asks `wsk_world_overlaps`, and a poster that would touch a person goes
back to its last place that touched no one — it stops against them. In
Chrome: dragged 300 toward You in steps of 50, it stops at y 170 and says
`block p0 by You`; dragged back, it moves (the control). A fast drag stops
where its last clear step was, not flush against the person; a program
wanting flush would search between the two.

**Named, not done**: no keyboard for moving an item; no lowering (a program
lowers by raising everything else, as the floor does); a move is not
undone by Escape.

### §5ab step 3, written before its code (2026-11-16): each seat repaints only what changed for it

Matthew chose it after pinch worked on his phone. Today every frame in
which anyone on the floor took a step redraws **every seat's whole
window** — 25 documents a second to every phone, the same whether one
person moved at the far end of the hall or everyone did. A room of phones
on one Wi-Fi is where that would show first.

1. **whisker: `wsk_world_rows(root, world, item, &y0, &y1)`** — the band
   of screen rows item i of a world covers in that window now, cut by the
   view (a torus's whole view, since its copies may be anywhere), band-
   snapped as `wsk_feed`'s rows are. 1 if it shows, 0 if not, WSK_E_NOTFOUND
   for no such world. A program that moves things knows *what* moved;
   only whisker knows *where that is on a screen*, so the arithmetic stays
   whisker's.
2. **The floor**, each frame, for each seat: for every person who moved,
   the rows of that person and of their words **before** the seat's places
   are brought up to date and **after**; the status line if a bump spoke to
   it. **Whole** only when its own view moved (following) or its own person
   walked — then every word's scale and fade, measured from its person,
   may change. The spans are merged; past two thirds of the window it is
   one whole document. A poster moved or raised still redraws every seat
   whole: a person's hand did that, not the clock.
3. **What is proved**: the bytes a seat is sent per second, before and
   after, with people wandering and that seat looking on; and **a canvas
   kept by partial repaints equals a full redraw, pixel for pixel**, once
   everyone has stopped — a row missed would be a smear left behind, which
   is exactly what to fear. The floor learns to stop the wanderers on
   request (`WHISKER_FLOOR_SETTLE`), a test's switch, so that there is a
   still moment to compare.

**What it came to**: **1,018 checks** (1,013): 5 for `wsk_world_rows` —
an item's band under a bar, one out of view showing nowhere, one cut at
the view's edge when zoomed, a torus's whole view, and NOTFOUND for what
is not a world (the control). Every earlier output — 43 files — byte-
identical. Web 122 (117): `seathost.py` measures the bytes, and a new
`repaint.mjs` compares the canvas.

- **What a seat is sent**, people wandering and that seat looking on,
  measured against the same program told to redraw whole
  (`WHISKER_FLOOR_WHOLE`): 56,441 bytes a second whole, **29,368 only what
  changed** — about half.
- **The canvas is right**: after five seconds of wandering kept by 89
  partial documents (and 2 whole), everyone stops, and the canvas equals a
  full redraw with **0 pixels different**; a canvas taken mid-walk differs
  from it by 17,711 (the control: the comparison sees change). And the check
  was proved able to fail: the floor built to skip the rows where people
  *were* left 25 pixels of smear, and the check said so.

**One thing the measurement taught**: the first build sent a document
for each span, and saved only 23 %. A document carries its frame whatever
its rows — backing, the floor and its clip path, the focus ring's four
bars, ~650 bytes — so three small ones cost nearly a whole window. One
document a frame from the first changed row to the last: 37.6 → 19.6 KB/s
where a document each had been 29.1. The frame's cost is whisker's to
look at one day (a box cut to the document's rows, a ring only where it
shows) — but every earlier partial document would change, so not here.

**Named, not done**: the wanderers are the worst case — nine walking
nonstop, three or four in view; a hall of seated people, each walking now
and then, saves far more. A seat's own walk still redraws it whole.

## An independent read, 2026-11-16 — posters to tooltips

Matthew asked for it before pinch. Two agents read the code from `092f5b2`
to `cae252f` cold, with the design but not my conclusions: one
`whisker.h`, one the hosts and the floor. Each finding below has a check
that fails before its fix; **1,003 checks** (995), the web **116** (106,
with a new `seathost.py` over raw sockets). Every earlier output — 43 files
— byte-identical.

**whisker.h**:

- **The walkers that choose and scroll went through a world in array
  order**, ignoring `order` and the topmost-first rule hit follows: a tap
  on a poster on top chose a row in the list beneath it; a drag on a
  movable poster scrolled a pane beneath it instead of moving it. Both now
  ask `wsk__wtop` — the item on top, on whichever copy — as hit does.
- **A poster was laid out from its clamped rectangle**: an item's box is
  cut to ±16,000 so a short can hold it, but a poster places its children
  from its corner, so a 1,600-wide poster at zoom 16 seen near its end had
  every child moved. Laid out from its true corner while a short holds it
  (to -32,000); past that, named.
- **A scrolling stack inside a poster** kept its offset in the caller's
  pixels, which do not scale: other rows at every zoom. Refused by name,
  as a field is.
- **A faded poster took the world's background as its own**; fading now
  goes toward a field of its own (`wbg`).
- And, from the reviewer's suspicions: a poster's factor is capped at 64
  times (a short length overflowed past it); a long press lets go of an
  item a drag held; opening a menu closes a tip.

**The hosts and the floor**:

- **One POST crashed the server**: a negative or huge `Content-Length`
  passed the "body all here" test and wrote outside the buffer. (Older
  than this work; seats made it reachable from every phone.) Bounded now.
- **Sixteen seats left no room for their own events**: event streams and
  POSTs shared sixteen slots, so with sixteen pages every POST — the
  heartbeat included — was refused and every seat timed out. Streams now
  live in the sixteen seat slots and requests above them; a seventeenth
  page is told 503.
- **A seat's number was reused, so a page that lost its seat spoke for the
  next owner** — its late "going" beacon dropped them. Seats carry a
  generation (`S n g`, `?s=n&g=g`); a post must match it.
- **The floor stepped and redrew on every wake**: a mouse moving made
  everyone walk faster, and a flood of hover posts made 10,092 documents a
  second. Frames are by the clock now: 25 a second, flooded or not.
- And: two people stepping toward each other in one frame could overlap
  and then pass through (each now sees the other's new place); a seat
  rejoining without its leaving heard gives back its person first; a
  seat's coming and going is never dropped from a full queue; a hidden tab
  stays away rather than rejoining every nine seconds; a seatless program's
  seat is always 0.

## A second independent read, 2026-11-16 — pinch to the chooser

Matthew agreed to it before several windows. The same two-reader shape:
one on `whisker.h` and `whisker_chooser.h` from `1d97b82`, one on the hosts
and programs. **Seven confirmed and four suspected in the headers, five
and four in the hosts** — and the fix to one of the hosts' found a
twelfth, older than any of it. Each has a check that fails before its fix
where it can be had (two pass on the old header only because an earlier
failure had already closed the chooser). **1,069 checks** (1,054); web 133
(127); Linux host 52; every earlier output — 44 files — byte-identical.

**whisker.h**:

- **A lost finger's lifting froze every press after it.** Since §5ad a
  press from another finger off the world was ignored while one was down,
  and a browser's cancelled touch never lifts — so one cancelled touch
  ended all input, the mouse's too. Now another finger's press presses
  afresh (the first let go), and so does a third finger's during a pinch.
  The rule a check had held — a second finger off the world ignored — was
  the rule that froze; the checks now hold the new one.
- **A menu opened over a dialog** — a right-click on its field, the
  program's usual context menu — closed the dialog without giving focus
  back, so typing went into the closed dialog and the chooser could never
  open again. A menu over a dialog is refused.
- **A press held as a dialog opens clicked beneath it on release**, and a
  second finger off a dialog cancelled the first's press on it, leaving
  OK drawn held. `wsk__press_end` lets go of a press, a drag, a selection,
  a divider, a pinch — on a dialog opening, closing, and a new finger.
- The Menu key in a dialog with nothing focused named the window; a
  dialog replaced by a smaller one left the larger on the screen.

**whisker_chooser.h**: a path too long to hold was **cut and answered**
— Save as would have written another name; now refused, never cut.
**Open answered the last file clicked, not the one the arrows chose.** Up
from a relative folder went to `/`; a name chosen in one folder was
opened from the next; row ids went wrong past 999; a name the lister did
not end was read past; the chooser counted itself open when its dialog
had been refused.

**The hosts and programs**: the code editor **cut a file over 400 KB and
saved the cut copy** (now refused, the open text kept); **opened a folder
as empty text and wiped the undo** (now refused); **said "saved" when the
disk took nothing** — and wrote over the file first (now written beside
it and renamed in, a failure leaving the old file whole). **The lister
let hidden names take the chooser's places**, so files went missing in
readdir's order (300 dotfiles and 10 files: 10 now, 256 before). The
page's finger ids could collide after 254 touches; a finger number from
the network is folded into range; a cancelled touch now lifts.
`host/web/editorfiles.py` and `host/linux/listertest.c` hold these.

**The twelfth**: `fit.h` dropped a band it could not split, without a
word. Sending it instead showed why it could not be split — **a memo
drew every visible line into every band**, so the code editor's 8-row
repaint carried all its text, 6.5 KB. It draws only the lines in the
document's rows now: the editor's largest document is 4,082 bytes with
nothing dropped, and a check holds a band to its one line.

**And the build**: RV-9's session was half way through a change across
its drivers, and every build here broke on its working tree. The suites
now build against **RV-9 as committed** — a `git archive` of its HEAD —
unless `RV9_WORKTREE=1`.

## 5au. Windows and macOS — the desktop window first (2026-11-20), written before its code

**Why.** D16's desktop toolkit is for gBASIC programs, and a gBASIC
program's users are on Windows and macOS as often as Linux. D23 says
the desktop host is built into the program; this step is that host on
the other two.

**Measured first** (cross-compiled with MinGW-w64 and SDL 2.30.9's own
MinGW release): every window program (`demo`, `input`, `edit`,
`floor`, `dock`, `tabs`, `form`, `code`) fails on Windows for **two
calls in `host_sdl.c`** — `setenv` (X11's window class) and `SIGUSR1` (a
test's snapshot) — one in RV-9's host stub (`clock_gettime`, which
MinGW's winpthread has), and the code editor for `realpath` and
`fsync`. `whisker.h` and RV-9's rasteriser compile
as they are. `whisker-client` and the browser host need **sockets**
(Winsock), and `--ssh` a child process with pipes: a step of their own.

**Steps.**

1. **The window programs** on Windows and macOS (this step).
2. **Sockets**: the browser host and `whisker-client` on Winsock.
3. **`--ssh` on Windows** (its own OpenSSH, `CreateProcess` with pipes);
   saved places in `%APPDATA%`.
4. Later, each its own question: a `.app` bundle and an `.exe`'s
   Explorer icon; **high DPI** (Retina, Windows at 150 %) — whisker's
   units are pixels, so a sharp window means drawing at the device's
   scale, which is a layout question before it is a host one.

**Rules for step 1.**

1. **One header of shims**, `host/linux/port.h` (the directory keeps
   its name; it is the SDL host's): `wh_ms` from `SDL_GetTicks64` on
   every platform (it already was); the window class set only where
   there is X11 to read it; the snapshot signal only where there is a
   `SIGUSR1`. For the editor: a full path (`realpath`,
   `_fullpath` with `\` turned to `/`), a flush to disk (`fsync`,
   `_commit`), and **replace-on-save** (`rename`; on Windows
   `MoveFileEx(…, MOVEFILE_REPLACE_EXISTING)`, since its `rename`
   refuses an existing name and a save would fail every time after the
   first).
2. **File names are UTF-8 on Windows too**: the program carries a
   manifest with `activeCodePage` UTF-8 (Windows 10 1903 and later), so
   `fopen` and the lister take the same bytes the chooser shows. An
   older Windows sees its own code page — said, not worked around.
3. **A drive's root is a root.** The chooser (`whisker_chooser.h`)
   knows `/` as the top; `C:/` is one too — up from it stays, a name
   joins after its slash, and a path starting `C:/` is not relative.
   Portable code in a portable header, so the main suite checks it on
   Linux. Listing the drives is not this step.
4. **Files open binary** everywhere they already say `rb`/`wb` (they
   do: `textfile.h` keeps line endings itself, §5aj; checked, not
   assumed, because a Windows text-mode `fopen` would turn every CRLF
   file into LF behind its back).
5. **macOS: Cmd is Ctrl.** whisker's chords say `WSK_MOD_CTRL`; on
   macOS the host sets it for **Cmd** (Cmd-S saves, Cmd-C copies), and
   Ctrl as well. **Option types**: the text filter that drops text with
   Alt held (Alt-x is a chord on Linux) does not apply there, since
   Option-e then e is how a Mac types é.
6. **One file on Windows** (D23): SDL linked statically, and libgcc;
   the `.exe` needs nothing beside it. macOS links the SDL it is given
   (Homebrew's), as Linux does — static there is a bundle's question.

**Checks.** What can fail here, and the controls:

- The Linux suite **cross-builds every window program for Windows**
  under `-Werror` when MinGW-w64 and SDL's MinGW release are present
  (`tools/sdl-cross.sh` fetches the release, pinned by SHA-256, into
  `~/.cache/whisker`), and says so when they are not.
- Each `.exe` **imports no `SDL2.dll`** (control: the same program
  linked against the import library does) and carries the manifest's
  UTF-8.
- **macOS: compiled, not linked** — `zig cc -target aarch64-macos`
  against SDL's own headers, `-Werror`, when zig is present.
- The chooser's drive roots in `src/test.c`, with `/` as before as the
  control.
- **Run under Wine** — `selftest.exe` with SDL's dummy driver — when a
  `wine` is on the path. There is none on this machine; **running is
  Matthew's to see** on a Windows and a Mac, or Wine's once installed.

**Not this step**: steps 2–4; a Windows or macOS build of RV-9's
patch-applying `run.sh` itself (the build script stays bash — a
Windows build is made from Linux or WSL, a Mac's on the Mac).

**What step 1 came to** (2026-11-20): as written, and four things the
writing did not know.

- **`SDL_MAIN_HANDLED`**: SDL on Windows renames a program's `main` to
  `SDL_main` and supplies its own — but only in a file that includes
  SDL's header, which whisker's programs do not (only `host_sdl.c`
  does). So the host defines `SDL_MAIN_HANDLED` and calls
  `SDL_SetMainReady()`: every program keeps its own `main`, and MinGW
  starts it even as a GUI (`-mwindows`) program.
- **One `.exe` is ~3.9 MB** (`-s`): SDL, the rasteriser, the wide font
  (300 KB) and the program, importing only Windows' own DLLs.
- **A drive in the chooser is Windows' only** (`_WIN32`, or
  `WSK_CH_DRIVES` for a test): on Linux `C:/x` is a folder named `C:`,
  and treating it as a top would be a bug there. So the checks are a
  file of their own, `src/drives.c` (9, four failing on the chooser
  before), and `test.c` holds the Linux side as the control.
- **`objdump | grep -q` under `pipefail` reads a match as none** — the
  same SIGPIPE coin toss §5aq found in the stack tool. The checks hold
  a tool's output before searching it.

**Checks**: the main suite gains `drives.c` (9) and one control in
`test.c`; the Linux suite gains five (198 → 203): eight programs build
for Windows under `-Werror`; `whisker-code.exe` imports no `SDL2.dll`
(a build without `-static` does); it carries the UTF-8 manifest (one
built without does not); ten files compile for Apple silicon and Intel
Macs under `-Werror`; Cmd is Ctrl in the Mac's preprocessed host and
not in Linux's.

**Run under Wine** (2026-12-01, Matthew installed Wine 10.0): the
Windows `selftest.exe` passes **the same 63 checks as Linux's, line for
line**, and `whisker-code.exe` **opens `café.bas`** — the old
`msvcrt.dll` does honour the manifest's UTF-8 there. The control: built
without the manifest, Windows hands the program the name in its old code
page (`caf\xe9.bas`), which is not the file's. Two checks (203 → 205).
**Still unrun**: real Windows (Matthew's VM, coming) and any Mac.

**Step 2 — sockets** (2026-12-01): the browser host and
`whisker-client` on Winsock. Matthew's Windows VM locked his machine the
same day, so Wine is the only Windows here until he runs it again.

- **`host/linux/net.h`**, beside `port.h`: a socket stays an `int` (as
  portable programs of this kind keep one), and what the two say
  differently is a call each — `net_start` (WSAStartup), `net_close`
  (`closesocket`: a socket is not a file there), `net_nonblock`,
  `net_pending` (a connect under way is `WSAEWOULDBLOCK`, not
  `EINPROGRESS`), `net_again`, `net_sndtimeo` (**Windows takes a DWORD of
  milliseconds, not a `struct timeval`** — passed one, it compiles and
  sets a timeout of whatever the first bytes say), `net_poll` (`WSAPoll`),
  `net_random` (`BCryptGenRandom`, not `/dev/urandom`).
- **`SO_EXCLUSIVEADDRUSE`, not `SO_REUSEADDR`**, on Windows: there
  `SO_REUSEADDR` lets another program bind the port out from under the
  host, and what POSIX's means — rebinding at once after a restart — is
  Windows' default.
- **The client reads and writes a connection through `io_read`/`io_write`**:
  `read`/`write` on POSIX, where a connection may be `ssh`'s pipes;
  `recv`/`send` on Windows, where it is always a socket. `--ssh` there
  says it is not yet (step 3), and names the tunnel that works.
- **A test's stdin is looked into, not polled** on Windows
  (`PeekNamedPipe`): `WSAPoll` takes sockets only.
- **Saved places**: `%APPDATA%/whisker/places` (an `XDG_CONFIG_HOME` still
  wins), no mode to set (the folder's rights are the user's), replaced
  with `wh_replace`; and **written in binary everywhere** — under Wine the
  first build wrote `\r\n`, and a places file should read the same
  copied between machines. Read in text mode, so one edited by hand on
  Windows still reads.

**Checks**: the Linux suite (205 → 207) builds every program's browser
host and the client for Windows under `-Werror`, compiles the browser host
for both Macs, and **under Wine runs Windows' own browser host and client
through `form.py`, `review4.py`, `keys.py` and `review5.py`** — the same
66 checks the Linux programs pass, two of them told `WHISKER_WINE` so they
check everything but a mode Windows does not have. `remote.py` and
`duplex.py` stay Linux's: they are `ssh`, step 3.

## 5at. A desktop font beyond ASCII (2026-11-20), written with its prototype

**Why.** The desktop window and `whisker-client` draw through RV-9's
`drv_svgwin.c` (D23 makes it the desktop's rasteriser, built in), whose
font is 95 ASCII glyphs. So the SDL host claimed no `WSK_CAP_UTF8`, and
on the desktop **a label with é was refused** (`WSK_E_TEXT`), a memo drew
every é as a marker (§5aj), and the code editor's title showed `?`.
`ui-backend-gap.md` §6 lists it as the desktop's first difference from
the browser. A gBASIC program with one French word could not open its
window there.

**Whose it is.** Drawing text is RV-9's code, so the change is **a
request to RV-9** (`docs/rv9-request-font.md`) carrying a patch
(`host/linux/rv9-font.patch`); until RV-9 takes it, the desktop build
applies it to its own copy (`host/linux/run.sh`), and stops when RV-9's
`font.h` names the switch itself. No byte of `whisker.h` changes:
whisker has measured text in characters for a UTF-8 host since §5r.

**Rules.**

1. **Behind `RV9_FONT_WIDE`**, which only the desktop build defines: the
   patched driver without it preprocesses to the original's tokens, so a
   board is byte for byte what it was.
2. **`<text>` is read as UTF-8, one cell a code point** — whisker's own
   count under `WSK_CAP_UTF8`, so layout and the rasteriser agree on every
   column.
3. **The glyphs** are DejaVu Sans Mono, the console font's face, at its
   size and baseline (RV-9's `mkfont.py`'s own sizing, repeated):
   **3,042 characters** — Latin-1, Latin Extended A, B and Additional, IPA,
   Greek, Cyrillic, punctuation, currency, arrows, maths, technical, box
   drawing, blocks, shapes, dingbats. `tools/mkfontwide.py` writes
   `host/linux/font_wide.c`: 304,200 bytes of glyphs, the console font's
   layout, found by binary search, once a character.
4. **Left out**, each because a cell cannot answer it: combining marks
   (they draw over the character before, and whisker counts each a
   column), format and control characters, private use, anything Unicode
   calls wide (two columns — §5aj's width table, still not built), and
   past U+FFFF.
5. **A character the font lacks is a hollow box in its cell**; **a broken
   byte is U+FFFD**, one cell a byte — so missing and broken look
   different. whisker itself never sends broken UTF-8 (it refuses it); the
   rule is for anything else writing to the driver.
6. **Box drawing and blocks fill the whole cell**: drawn four times over
   across the face's own advance (9.6 px at 16, not 10) and em, then
   box-filtered down. The first version drew them as text and every line
   was lighter at each seam between cells; a full block had a pale column.
7. The SDL host claims `WSK_CAP_UTF8` when the driver defines
   `RV9_FONT_UTF8`, so **`whisker-client` says `caps=17`** on the wire.

**What a program sees.** Labels, buttons, fields and tabs with é, Ω or
→ are drawn on the desktop instead of refused; a memo and the code editor
draw such text instead of markers (control characters are still markers);
a file's name with é is the editor's title. 日 and an emoji are drawn —
as a box, one column.

**Cost.** `whisker.h`: nothing, in any profile. The desktop binary:
**+311,018 bytes** (`whisker-code`, 205,333 → 516,351 text: the table,
its 6 KB of code points, ~700 bytes of code). A board: nothing.

**Checks** (the Linux suite, 180 → 198). `host/linux/fonttest.c` draws
through RV-9's driver built both ways: é an e with an accent in one cell,
Ω Ж ▸ a cell each, ─ joined across cells, 日 a box, a stray byte and a cut
sequence U+FFFD with the text after them unmoved, `text-anchor="middle"`
by characters — **7 of them fail on the board's build** (the control),
and **every ASCII character and entity draws the same pixels in both**.
`selftest.c`: é typed through SDL's own text event goes into a field and
the window draws it, and the same field with `caps = 0` is refused (the
control). **Rebaselined on purpose**: `duplex.py`'s "the native client
was sent a marker" — it is sent é now; the marker check moved to a screen
on the wire that says `caps=16`.

**Not this step**: two-column characters (CJK, emoji — a different font,
~20,000 glyphs, and the width table first); combining marks; proportional
faces (§9.2); a board's font (Latin-1 alone would be 9,500 bytes, today's
ASCII font's size — not asked for, since nothing on the C5 types past
ASCII).

**By eye**: the code editor (`run.sh --code`) on a file with é, Greek and
a box drawn in ─ — looked at in its own window's pixels, 2026-11-20; and
`/tmp/whisker-host/font.ppm`, the test's picture. **Matthew, 2026-11-20,
on a test file of his own (`whisker-font-test-café.txt`): "everything
looks right.. all the fonts."** The request went to RV-9's session the
same day.

## A fifth independent read, 2026-11-20 — cells to remote polish

Three iterations since the fourth (§5aq–§5as). The same two-reader
shape, from `f4e39bb`: one on `whisker.h` and the chooser's change, one
on the hosts and the client. **Five in the header (all confirmed by
running), nine in the hosts (all confirmed)**. Each was fixed with a check
that fails before its fix, except the two named last. **1,454 checks** (1,440);
the Linux suite gains `host/web/review5.py` (18; 162 → 180). Every
earlier output byte-identical.

**The header**:

- **Two windows sharing `nest` shared their submenus.** §5ar kept level
  2's link in level 1's own tree, and a floated dock pane's window
  (`wsk_dock_window`) shares every tree: one window's Recent opened in
  the other at the first's place, unasked and never repainted, and
  either one closing cut the other's. Levels past the first now live in
  the root's toolkit (`ui.olev`, §5ar rule 3 as changed). The
  menu trees hold nothing of what is open any more, so the reviewer's
  "a program rebuilding an open menu's tree loses its submenu" went with it.
- **A grid as a poster took a field**: the grid's check returned before
  the poster's refusals (FIELD, MEMO, SOURCE). It makes them first.
- **A grid opened as a menu was measured as a column**: 64 rows a
  button, 270 deep for a 2×2 of 58 — and then the whole window
  refused to draw (`WSK_E_FIT`). A menu's size asks a grid as a grid.
- **A submenu button in a row inside a menu drew ▾** though it opens
  beside: the menu's marker was on the overlay's copy only. Child copies
  carry it.
- **Without menu keys** (`-DWSK_NO_MENUKEYS`, submenus kept), Enter on a
  focused bar button that opens another menu swapped the open one with
  no CLOSE. It closes as menus do. Probed in `src/run.sh`, since
  `test.c` builds at the default.
- On the way: a §5f depth check had left a widget array on the stack
  unzeroed; the tree's new pointer moved the stack layout, so the
  check read garbage flags. It zeroes them now.

**Cost**: default +120 bytes, `WSK_PANEL` +16, `WSK_MINIMAL` 0. The
deepest default drawing chain is +16 bytes, with `wsk__overlay` kept
inline in `wsk__doc`; out of line it was +80. A toolkit program's own
frame grows by its `wsk_ui_t` (+36) and 4 bytes a tree.

**The hosts**:

- **A listening client gave its key to whoever dialled it.**
  `whisker-client --listen` with `WHISKER_KEY` set sent ` k=<key>` in the
  hello on every accepted connection. The key now goes only to a program
  the client dialled; a dialled display is never asked for one (§5as).
- **The page put its key on every image**: another site's, a
  scheme-relative one, a `data:` URL (spoiling it). Only its own
  server's paths are keyed now.
- **A program's title reached the client's terminal raw**: ESC and BEL
  in an `N` or `O` line were copied to stderr and the window. Control
  characters and broken UTF-8 become `?` in the client. The host makes
  every title whole UTF-8 with no control characters.
- **A file name cut mid-character made the title invalid UTF-8**, and a
  name over ~44 bytes cut " -- whisker source" off. The editor cuts
  the name, between characters, to leave the rest whole.
- **`--save` over a `places.new` already there kept its mode** (0644,
  with a key in it) and followed a link. It is made new (`O_EXCL`,
  `O_NOFOLLOW`) at 0600.
- **A places line over 1,023 bytes came apart** on the next save, its
  tail left as a stray place. Long lines are carried whole, a long one
  is never read as a place, and a save that long is refused.
- **A duplex hello in CRLF with the key last was refused**; and **an
  image name over ~116 bytes lost its key** past the request's cut
  (403). The path buffer is 512 bytes.
- **Not fixed**: `whisker-client --key K office` dials `office` as a
  port, though `office --key K` works. A lone service name (`http`)
  reads as a place, where it used to be dialled as a port. Both are
  argument order, written here rather than guessed at.

## 5as. Remote polish — a key for pages, saved places, a window's title (2026-11-19), written before its code

What §5al and §5am left named and unbuilt, the three a person meets first
running a program remotely: a page on a network anyone there can open; a
client that must be given its address every time; and a client window
titled "whisker-client" whatever it shows. With them, the host contract's
own missing pair, **retitle and raise** (`ui-backend-gap.md` §8 item 2).

1. **A key for pages.** A host listening **beyond this machine**
   (`WHISKER_LISTEN` not a loopback address) makes a random key at start
   — 128 bits from `/dev/urandom`, as hex — and prints the address with
   it (`http://host:8090/?k=…`). Every request then carries it — the page,
   its stream, its posts, its images (`k=` in the query) — and a duplex
   connection says it on its first line (`WHISKER 1 … k=…`); without it,
   **403** for a request, `E key` and closed for a stream, **before
   anything is read or sent**. Compared in constant time. `WHISKER_KEY`
   sets one instead (a script's, or to have one on loopback too — a
   machine with other users); **on loopback with none set, nothing
   changes**: SSH is still the lock (D25), and every check before this one
   connects as it did. A program that **dials** a display (§5am) needs no
   key: it chose where to go. The page keeps `k` from its own address and
   sends it on; `whisker-client --key K` or `WHISKER_KEY` sends it. A key
   is not encryption: on a network a page's traffic is still plain, and
   the wire says so.
2. **Saved places in the client.** `whisker-client --save NAME <what you
   would have typed>` saves the words and connects; `whisker-client NAME`
   connects to them again; `whisker-client --places` lists them. One line
   a place in `$XDG_CONFIG_HOME/whisker/places` (else
   `~/.config/whisker/places`), `NAME word…`, written mode **0600** since
   a key may be among the words, rewritten whole (a temporary file
   renamed) so a crash leaves the old list. A name is a word that is not a
   port or `host:port` and does not start with `-`; a word with a space in
   it is refused at saving rather than split at reading.
3. **A window's title, and raising it — in the host contract.**
   `wh_title(win, title)` and `wh_raise(win)`. SDL: the window's own title
   and `SDL_RaiseWindow`. The wire gains two messages, `N <win> <title>`
   and `F <win>`; a joining screen is sent `N 0 <title>` — window 0's,
   from `wh_open` — before any `O`. The page sets its tab's title from
   window 0's and a panel's caption from the rest, and brings a panel to
   the front on `F`; the client titles its windows from `N` ("whisker —
   <title>") and raises on `F`. A screen ignores a message it does not
   know — the page and the client already did, and the wire now says so.

Not here: TLS (a library choice, D23); the relay for an SSH server
without forwarding; Windows and macOS.

### Done criteria

1. Every earlier check unchanged — loopback with no key set behaves as
   before, which every existing host check proves by connecting as it did.
2. **The key**: listening beyond loopback, the printed address carries a
   key; the page, the stream, a post and an image without it refused, a
   wrong key refused, and **with it served** (the control); a duplex line
   without it, `E key`; `whisker-client --key` drawing through it;
   `WHISKER_KEY` on loopback demanding it; a dialled display untouched.
3. **Saved places**: `--save`, then the name alone connects to the same
   program; the file 0600, one line; a second save replacing the first of
   that name; `--places` listing; a word with a space refused; an unknown
   name a usage message, not a connection to a host of that name.
4. **Titles**: a stream's joining starts `N 0 <the program's title>`; the
   client's window title is it, through `wh_title` too; a page's tab
   title is it (Chrome); `F` raises a panel in the page.
5. The wire written: `docs/wire.md` §1, §2, §7.

**What it came to** (2026-11-19): as written, `whisker.h` untouched.

- **Two faults the controls found in the key's own first build**: the
  page was matched as exactly `/`, so `/?k=…` was a 404 — a keyed page
  could never load; and an image's query was taken as part of its file
  name, so every image on a keyed page would have been missing. Both
  showed only because each refusal sits beside the same request served.
- **Found driving Save As over the wire: the chooser never gave its name
  the keys.** Typing after Ctrl-Shift-S went nowhere until the name was
  clicked — §5ae's tests had always clicked it first. Saving, the name
  now has the keys at once and all of it is chosen, so typing replaces
  it. **One output rebaselined on purpose**: `chooser.ppm`, 522 pixels,
  all in the name field — the name chosen, the caret at its end.
- **Titles**: the code editor's window is named for its file, and named
  again after Save As; a second Ctrl-N raises the scratch pad rather than
  doing nothing — the contract's two new calls each with a caller. The
  client says its window's title on stderr, which is how the check reads
  it under SDL's dummy driver.
- **`test.py` rebaselined on purpose**: a stream's joining now starts
  `N 0`, and the page asks for its stream through `keyed(…)`; the check
  now asserts the title line rather than stepping past it.

**Not verified**: a page bringing a panel to the front on `F` — the
host sending `F` is checked, the page's handling only read; and the
window title in a real desktop's title bar, which is Matthew's to see.

**Checks**: 26 in `host/web/keys.py` (Linux suite 136 → 162) — the key
made and printed; the page, the stream, a post and an image refused
without it, with a wrong key, one too long and one under another name,
and each served with it; `E key` on a duplex line; loopback with no key
untouched; `WHISKER_KEY` on loopback; the client refused without
`--key` and drawing with it, its window titled from the program's; a
dialled display shown with no key; `N 0` first, the file's name, and
again after Save As; Ctrl-N twice, `O` then `F`; saved places — saved
and connected, the file 0600 and one line, the name alone connecting
with the key, a second save replacing, `--places`, a spaced word and
an unknown name refused. One in `test.c` (1,439 → 1,440): Save As
typed into at once, failing with the fix taken out. Two in the web
suite (194 → 196): the title line on joining, and the tab's title in
Chrome.

## 5ar. Submenus (2026-11-19), written before its code

The second of `ui-backend-gap.md` §8's larger gaps: gBASIC's `menu`
nests (`menu(window, parent_menu, …)`, a window's checker allowing
"items, separators and submenus"), and whisker opens **one overlay at a
time** (§5l: "a submenu is a later question"). This is that question.

1. **`WSK_SUBMENU` (16) in a button's `flags`**: the button **opens
   tree `sub`** of the root's `nest` itself — no program glue — and is
   drawn with §5t's triangle at its end (one `<path>`, every host), its
   natural width a font wider for it. Refused on anything but a button,
   and beside `WSK_DEFAULT` (Enter in a field would open a menu).
2. **Where it opens**: from a button **in a menu**, *beside* it — right
   of the menu, its first item level with the button; with no room
   there, left of the menu; moved up to stay on the screen. From a
   button **anywhere else** — the window (a menu bar, free) or a dialog
   (a drop-down) — *below* it, as `wsk_ui_open` places a menu (§5l).
   Taller than the screen refused unless it scrolls, as §5l.
3. **A chain, and the struct gains nothing.** Every tree already has
   `over`, `ox`…`oh`, `ohi`; they were the root's alone. Now **an open
   overlay's own tree names the menu open from it** in those same
   fields: the root names level 1, level 1's tree names level 2, up to
   four (`WSK_OVER_MAX`). A link below the root counts only with `ow`
   above 0, so a tree zeroed by hand is never read as open; a tree
   already in the chain is refused (a menu that opens itself). The trees
   written are the caller's, in RAM, as a scroll is (§5i). **Closing
   clears every link it passes**, so a menu reopened opens alone.
   ***Changed 2026-11-20 by the fifth read***: two roots sharing `nest`
   (a floated dock pane's window) shared those links — one window's
   submenu drew in the other. Levels 2 and on are **the root's own**
   now: `wsk_olink_t olev[3]` in the toolkit's `wsk_ui_t`, which
   `wsk_ui_init` points the root's `olev` at. Level 1 is the root's
   fields as before; a root with no toolkit opens no submenu. The
   struct gains a pointer (default only).
4. **Drawing and hit**: levels in order after the root, each on its own
   backing, each with its own key ring; hit asks the deepest level
   first and nothing falls through, as §5l.
5. **The toolkit**:
   - a click on a submenu button **opens** its level, closing anything
     deeper — no CLICK, no CLOSE;
   - the pointer **resting** (§5aa) on a submenu button in a menu opens
     it, and resting on another item of that menu closes what hangs from
     it — no delay yet (a menu crossed diagonally may switch; Qt's
     "sloppy" delay is a later question);
   - a click on **any other button in a menu**: CLICK, then every menu
     closes — down to a dialog, which stays — and **one CLOSE**, naming
     the first menu of the chain;
   - a press on **no level**: every menu closes, CLOSE, and nothing
     beneath is pressed (a dialog's modal rule stands; a menu over it
     closes); a press on a **shallower** level closes what hangs below
     that level and goes on there;
   - **keys, in the deepest menu** (§5y): Up, Down, Home, End as before;
     **Right**, or Enter on a submenu button, opens it with its first
     button reached; **Left** closes the deepest submenu back to its
     button; **Escape** closes the deepest level;
   - **notes**: CLOSE when the chain's first menu closes, nothing when a
     submenu closes under an open menu, nothing on opening — the program
     keeps its trees current, as it keeps every tree.
6. **Profile**: `WSK_NO_SUBMENU`, set by `WSK_PANEL` (a menu on a touch
   panel is one deep) and implied by `WSK_NO_OVER`; the flag refused by
   name there. **Without the flag, byte for byte as before.**

Not here: switching menus along a menu bar by resting on the next one
while one is open; a delay before resting opens.

### Done criteria

1. Every earlier output byte-identical; every profile builds.
2. **Placement by hand**: beside on the right; on the left near the
   right edge; moved up near the bottom; below a menu-bar button; too
   tall refused and the scrolling control accepted.
3. Drawing: the submenu after the menu's items, the arrow drawn, and no
   arrow on a plain button (the control).
4. Hit: the submenu's item over the menu's; its padding nothing.
5. The toolkit: click opens with no CLICK; rest opens and a sibling
   closes; a choice in a submenu is CLICK then one CLOSE, all closed and
   every link cleared (reopened alone); a press outside, CLOSE; a press
   on level 1 closes level 2 only; Right, Left, Enter, Escape; a cycle
   refused; the fifth level refused.
6. A drop-down in a dialog: opens below, a choice closes it and the
   dialog stays.
7. At the pixels: a menu and its submenu, each opening repainted alone
   equal to a full redraw, and closing leaving the screen as before.
8. **The demo**: `form.c` gains a menu bar — `Form ▸` with Clear,
   Submit, and `Fill in ▸` a submenu of people — in both hosts.
9. The bytes and the stack.

**What it came to** (2026-11-19): as written, with one addition the
picture asked for, and every earlier output byte-identical (53
compared).

- **The arrow says which way the menu opens**: the first picture drew
  "File ▸" in the bar over a menu that opened *below* it. A menu's copy
  is now marked when it is laid out (`omodal` 2, whisker's, in the copy
  only), and a submenu button draws ▸ there and ▾ anywhere else.
- **`wsk_over_rows` answers for every level**, so each place that
  closed "the" overlay and repainted its rows — opening another menu, a
  dialog, the toolkit's dismissals — repaints the whole chain without
  being touched. With one level it is the range it always was.
- **The press that dismisses a menu still presses nothing**; a press
  on a shallower level is a new rule, and goes on to what it pressed.
- **Resting over the gap between a menu and its submenu keeps it
  open**: only resting on another *item* closes it — the pointer
  crossing the menu's padding on its way would otherwise have closed
  the submenu it was heading for.

**Measured** (RISC-V `-Os`): **submenus cost the default 1,496 bytes**
(`module_nest`, built without them); `module_shape` +488. **`WSK_PANEL`
+96 and `WSK_MINIMAL` +40** — the toolkit's closing paths now go
through one helper, and the flag's refusal; that is the shared
restructuring, not submenus, and it is recorded rather than hidden. The
stack: **the panel's drawing chain unchanged** (`wsk_check_in` +16, which
runs before drawing, never beneath the rasteriser); at the default
`module_compose`'s chain +48, inlining in `wsk_part`.

**48 checks** (1,391 → 1,439): 43 in `test.c` — File's menu below it at
0,30 80×80 and Recent's beside it at 80,54 56×56, by hand; no CLICK for
either; drawn in order, an arrow on File and Recent and none elsewhere
(the control); hit in the submenu, its padding nothing; a choice in it
CLICK then one CLOSE, every link cleared and File reopened alone;
resting opens, crossing the gap keeps, resting on New closes silently;
a press on New closes Recent's and clicks New; a press off both, one
CLOSE and nothing beneath; Down, Right, Left, Enter, Escape twice; the
right edge (left of the menu, 264), the bottom (moved up, 244), a
cycle and a fifth level refused; a drop-down in a dialog — below Pick,
Escape closing it alone with CLOSE, a choice closing it, a press off
both closing it, the dialog staying throughout; the flag on a label,
beside DEFAULT and naming no tree refused, and the control. Two
mutations — the beside rule off by a pixel, resting never closing —
each failed a check. The panel's refusal in `run.sh`. At the pixels
(`submenu.ppm`): File, Recent, both closed — each repainted alone equal
to a full redraw, and the screen at the end the screen before — looked
at. **The demo**: `form.c`'s menu bar, Form ▾ with Clear, Fill in ▸ and
Submit, opened by whisker with no code of the program's; `form.py`
opens both and fills the form from the submenu (10, web 194).

## 5aq. Cells — a grid whose parts may span (2026-11-19), written before its code

The first of `ui-backend-gap.md` §8's larger gaps. gBASIC's `cells`
holds `row`s, and a part in one may say `across:` and `down:` — Qt's
`QGridLayout`. whisker's stacks are one axis each and §5n's header lines
columns up, but **nothing spans**: a field across three columns can be
faked with a nested row, a memo down two rows cannot be faked at all.

### The decision: one tree, each item placed

Rows as separate trees (as a table's are) cannot carry a part *down*
into the next row: it would be drawn by one tree into another's area,
and hit, repaint and focus would each have to know. So a grid is **one
tree whose items are placed in cells** — what Qt's `addWidget(w, row,
column, down, across)` says, and what gBASIC's own `ui.at` reads back.

1. **`overflow = WSK_GRID`**, beside `SCROLL`, `WRAP` and `WORLD`: a
   layout mode, as those are. `cells`, a new pointer on the tree, is
   the caller's array, one **`wsk_cell_t`** per item — its `row` and
   `col` from the top left, `across` and `down` (0 means 1), and a
   height: `tall` in pixels (0, its natural) and `grow`, its share of
   height left over. **Bytes and shorts, no pointer**: a module's
   cells may be `static const`. A grid with no `cells` is refused,
   `WSK_E_KIND`.
2. **Columns are as wide as their widest part**; a part's width is its
   `size` or what it would be in a row — `size` and `weight` mean
   *across* in a grid, as they do in a row. A part spanning columns
   that together are narrower than it **widens the last of them**.
   What is left of the width goes to columns by **weight**, a column's
   being the largest `weight` of the parts ending in it; with none,
   the grid sits at the start.
3. **Rows, the same down**: as deep as their deepest part (its `tall`,
   or its natural depth at the width its columns gave it — so a
   wrapping paragraph in a cell is as deep as its lines), a spanning
   part deepening its last row, the rest shared by `grow`.
4. **A part fills its columns across, and down is its own depth,
   centred in its rows** — unless it grows, when it fills them. That
   is Qt's own default: a line edit beside a tall memo stays a line
   edit, centred. `gap` is between columns, `lgap` between rows
   (`WSK_SAME`, the gap), padding around.
5. **Refused, never rearranged** (D10): **two parts in one cell**
   (`WSK_E_FIT`, naming the second); a cell past column 16 or row 32
   (`WSK_GRID_COLS`, `WSK_GRID_ROWS`, a program's to raise — a longer
   form is a grid in a scrolling column); columns or rows that do not
   fit the area (`WSK_E_FIT`, the first part crossing the edge); a
   divider in a grid; a grid as a table's row (§5n). **A grid does not
   scroll itself** — put in a scrolling column it scrolls as any
   stack's child does, its natural extent its columns and rows.
6. **Everything else is a stack's**: hit, the rows a part repaints,
   Tab in declaration order, off parts, a nested stack in a cell —
   each already asks `wsk_rect`, and a grid answers it. Placement is
   the only new thing.
7. **The profile**: `WSK_NO_GRID`, set by `WSK_PANEL` (a board's keypad
   is rows), refused by name there — the overflow says `WSK_GRID` and
   the tree is `WSK_E_KIND`. `WSK_NO_NEST` implies it: a grid measures
   through nesting's arithmetic. The columns and rows are worked out
   in a function of their own, out of line, so **only a grid pays its
   frame** (16 + 32 shorts).

**Found in gBASIC on the way, and theirs to fix**: its Qt backend moves
to the next column by one after a spanning part (`grid_col++`, the span
applied afterwards), so `qt_cells_test.bas`'s `help_me`, after `agree`
across 4, sits in column 1 **under** `agree` — Qt allows the overlap
and the fixture never asks `help_me`'s column. A whisker backend would
be refused there, by rule 5. A `ui_whisker.c` places a row's parts one
after another, each past the last one's span and past any cell a
`down:` from above already holds.

### Done criteria

1. Every earlier output byte-identical; every profile and switch
   builds under `-Werror`.
2. **gBASIC's fixture by hand**: `qt_cells_test.bas`'s window, labels
   in cells of their own as its backend makes them, every part's
   rectangle worked out on paper and asserted — and the same items as
   a plain column, misplaced (the control).
3. Weight shares width and grow height; with neither, the grid at the
   start; a spanning part widening its last column, and deepening its
   last row.
4. Each refusal of rule 5 beside a control that passes.
5. Hit: every part's centre names it, the gap between two cells names
   nothing; a stack in a cell is descended.
6. A part's rows repainted equal a full redraw.
7. A grid in a scrolling column, scrolled; a wrapping paragraph in a
   cell as deep as its lines.
8. Tab walks the fields in declaration order.
9. At the pixels, through RV-9's rasteriser: a form, looked at.
10. **A demo** — `host/linux/form.c`, `run.sh --form`, both hosts: a
    form in cells with §5ao's and §5ap's words in it (a password, a
    hint, a default button, a read-only memo, a striped list), so
    Matthew has them in a window at last.
11. The bytes and the stack, `nm -u` clean for RISC-V.

**What it came to** (2026-11-19): as written, and every earlier output
byte-identical (52 compared with the commit before).

- **gBASIC's window by hand**: ten parts, every rectangle on paper first
  — columns 60, 130, 60, 160, 30, the two weighted ones sharing 228;
  `notes` across three, 362; `agree`'s 200 widening column 3; `help`
  deepening row 2 to 64 and `agree` centred in it; `tall` down two, its
  60 deepening row 4 — and all ten matched at once. My own arithmetic
  was wrong twice in the checks (the leftover height is 74, not 66; a
  300-wide grid fits), each found by a check that failed, not by
  whisker.
- **The fields needed buffers to be Tab stops** — §5j's rule, which the
  first Tab check met: a field without one is read-only text.
- **Folding the two passes into one walk** saved 68 bytes; the rest is
  the arithmetic itself.

**Two faults in the stack tool, found measuring this**
(`tools/evidence/stack/`), neither in whisker:

- A tail call written `auipc t1` + `jr t1` carries two relocation lines,
  and `depth.py` looked back only one — so every such jump was also
  reported "UNRESOLVED indirect call". The depths were right; the
  warnings, at HEAD too, were noise. It looks back past them now.
- **"no `<path>` in it at all" was a coin toss.** `grep -q` stops at the
  first match, `strings` dies of SIGPIPE, and under `pipefail` that read
  as no path. Every default-tier module does contain the literal (the
  tree's arrows, §5t); `-DWSK_MINIMAL` still has none, the control. No
  document had quoted the wrong answer.

**Measured** (RISC-V `-Os`): **cells cost the default 1,840 bytes**
(built without them); `module_shape` 21,104 → 22,956 (+1,852),
`module_nest` +2,148; **`WSK_PANEL` +4** (the refusal), `WSK_MINIMAL`
unchanged. The stack: **the panel tier, which the boards build,
unchanged frame for frame.** At the default the tree's new pointer makes
every frame holding a tree copy 16 bytes larger (`wsk__stack` 288 → 304,
so each level of nesting 320 → 336), and the deepest chain is now a
grid's measurement, 2,544 → 2,608.

**31 checks** (1,360 → 1,391): 23 in `test.c` — the window by hand and
the plain column as its control; every part's centre hit, the gaps
between cells and the space above a centred part naming nothing; drawn;
`help`'s rows; grow and weight; each refusal beside a control (no cells,
two parts in one cell — `help` where gBASIC's backend puts it — past
column 16, a divider, too narrow, too shallow); Tab in declaration
order; in a scrolling column, scrolled; a wrapping paragraph 54 deep at
200 and 84 at 120. The panel tier's refusal in `run.sh`, the default
the control. At the pixels (`cells.ppm`): the memo's well under the
name's at the same x and width, reaching below the second row's label,
OK across both columns, and a keystroke's rows repainted alone equal to
a full redraw — looked at. **The demo**, `host/linux/form.c` (`run.sh
--form`, both hosts): a sign-up form with a hint, a password, a default
OK, a read-only licence and a striped list; the Linux suite starts it
(136), and `host/web/form.py` (7) drives it over HTTP — hints drawn,
the password sent as stars and never itself, Enter in a field pressing
OK, a form submitted (191).

## A fourth independent read, 2026-11-18 — tabs to read only

Overdue: nine iterations since the third (§5ah–§5ap). The same two-reader
shape, from `98a08d9`: one on `whisker.h` and `whisker_tabs.h`, one on
the hosts, the wire and the client. **Eight in the headers (seven
confirmed by running), ten in the hosts (eight confirmed)** — each fixed
with a check that fails before its fix, except the slow screen, named in
`wire.md` §7. **1,360 checks** (1,338); the Linux suite gains
`host/web/review4.py` (12). Every earlier output byte-identical.

**The headers**:

- **A wrapping memo narrower than a tab hung for ever**: a soft row
  starting with a tab wider than the room took nothing, so every walk of
  rows — drawing, a click, the arrows — never ended. A row now takes a
  character at least. (§5ai; any memo under ~8 columns, or `tab` above
  the room, which the check allowed.)
- **§5an's off parts were still reachable four ways**: an open menu's
  keys walked to an off item and Enter chose it; a focused list's keys
  chose an off row and Enter clicked it; a right-click focused an off
  field and `wsk_ui_paste` then wrote into it; a movable world item that
  was off was still dragged. Each is passed over now — the list's keys
  step past an off row, and a world drag on one pans instead.
- **Focus stayed in a tab's body after the program removed or switched
  the tab** (Studio's own flow: ASKED, then remove), and typing went into
  a field no one could see. Fixed in the toolkit, not the tabs header:
  **a focus under no tree shown is not given keys** — the same answer for
  a dock pane the program closes, or any rebuilt window.
- **A tab name of 12–23 bytes** was taken but cut as the bar's widget
  id, so the chosen tab was never scrolled into view; names now fit an
  id (11 bytes) or are refused. A tab added before the one whose close
  was asked moves `asked` with it.
- **`-DWSK_NO_TABCHAR` let a tab into a memo** as a silent one-column
  gap (§5aj's markers took it); it is refused, as the switch says. The
  run checks it now.
- **A memo that types tabs, gone off while focused, trapped Tab**; and
  **a finger held on an off part could never be told why** — the tip's
  rest now starts from what is under the finger, off or not.

**The hosts**:

- **The code editor: two seats' edits.** A deletion moved other seats'
  carets twice (clamped, then shifted); and an edit whose common prefix
  ended inside a character (é replaced by è) moved another caret into
  it — the next key from that seat made the document invalid UTF-8 and
  **every screen stopped drawing**. Both ends of an edit are now between
  characters, and carets move once.
- **One clipboard for every seat**: two pastes arriving together, one
  viewer got the other's text. Each seat has its own; `wh_paste` and
  `wh_copy` use the seat of the event being answered.
- **`WHISKER_DISPLAY` naming a machine that does not answer froze the
  program** for the length of a TCP timeout, again every three seconds.
  The dial is non-blocking, finished by the poll.
- **Sixteen silent connections held every slot** — no page loaded, no
  screen joined, seated pages timed out. A connection that is not yet a
  screen is closed after five silent seconds; a dialled one keeps alive.
- **A paste over 8 KB dropped its viewer** (a duplex line filled the
  buffer). Lines may be 64 KB, the client sends up to 30,000 bytes of
  clipboard, and a longer line is passed over with the seat kept.
- **One seat's pointer flood dropped another's keys** (the shared queue
  full). Motion not yet taken is merged; a stream is not read while the
  program is behind.
- **The client never showed a window already open when it attached**:
  `O` came before window 0 existed. Remembered and opened with it.
- **A file named beyond ASCII** cut mid-character in the status line —
  refused at start ("a NUL byte"), or a blank window on a screen without
  UTF-8. The name is cut between characters and `?` stands for what a
  screen cannot draw.
- Lesser: events after `G` in one POST were still the seat's; the
  editor's 32 remembered viewers never forgot one (the oldest goes now).
- **Not fixed: a slow screen slows every screen** — documents are
  written to each in turn, up to a second's wait on a full link. Queues
  per screen; named in `wire.md` §7.

## 5ap. Striped rows and a part that is read only (2026-11-18), written before its code

The last two of `ui-backend-gap.md`'s small gaps: gBASIC's `striped`
(Qt's `alternatingRowColors`) and `read_only` on a **memo** — a field
could already be read only by having no buffer, but then it can be
neither selected nor copied, and a memo without a buffer is a label.

1. **`stripe`, a byte on the stack**: 1 fills its odd items, 2 its even
   ones — a list drawn **a slice at a time** (§5e) starting at an odd
   row says 2, so the stripes stay with the rows as they scroll. The
   fill is **derived, not chosen**: the tree's background an eighth of
   the way to its ink, so it follows any theme and nothing new is
   stored. Drawn as a chosen row's box is, behind the item — a label's
   text, a table row's cells — and **never over** what is chosen
   (`selfill` wins) or over an item's own fill. The palette gate gains
   it: white on it 4.5:1 or more, and 10 ΔE from `selfill` in every
   vision, since a stripe must never be mistaken for the choice.
2. **`WSK_READONLY` (8) in `flags`**, on a field or memo with a buffer
   (refused elsewhere, as §5ao's are): it takes the focus, shows its
   caret, moves, selects and copies — Ctrl-A, Ctrl-C, Shift-arrows, a
   double-click — and **changes nothing**: typing, Backspace, Delete,
   a memo's Enter and typed tab, Ctrl-X, Ctrl-V, undo, Ctrl-Backspace
   all used and doing nothing (none of them the program's), and
   `wsk_ui_paste` refuses it. A read-only field's Enter is still ENTER
   (and §5ao's default). **The program may still write the buffer** —
   read only is the person's, as Qt's is.
3. **Byte for byte as before** with `stripe` 0 and no `WSK_READONLY`.

Done when: a striped list's odd rows in the stripe and its even rows
not, a chosen odd row in `selfill` and not the stripe, `stripe` 2 the
other parity; a table's rows striped behind their cells; the audit's
two new lines, each able to fail; a read-only memo: focused by a tap,
the caret moved by arrows, Shift selecting, Ctrl-C a COPY — and each
editing key and typing leaving the buffer as it was, with an open memo
the control; `wsk_ui_paste` refused; the flag refused on a button; the
bytes; a picture of a striped list.

**What it came to** (2026-11-18): as written, and every earlier output
byte-identical.

- **`wsk_init` must set every new tree field**: the first build left
  `stripe` to whatever the caller's stack held, and five earlier checks
  failed at once — trees refused as `stripe` 3, lists striped no one
  asked for. §5an's `wsk_clone` lesson again, on the tree this time.
- **The stripe is drawn in two places**: a stack row's box (a table's
  row, behind its cells — where a row's own fill went) and, for a
  label, text item or check, a box before its text; a button's own
  box covers it, so a button in a striped list stays a button. Under a
  choice, `selfill` alone.
- **Read only** is one branch in the key handler, after typing: the
  keys that would change the buffer are *used* and do nothing, so none
  falls to the program as a chord; typing is refused where it is
  checked; `wsk__types_tab` says no for a read-only memo, so Tab walks;
  `wsk_ui_paste` answers `WSK_E_KIND`.

**Measured** (`module_nest`, RISC-V `-Os`): **+128 bytes at the default,
+160 at `WSK_PANEL`**; the stack unchanged (2,544). The tree gains a
byte in the padding after `select`.

**24 checks** (1,314 → 1,338): 18 in `test.c` — no stripe anywhere with
`stripe` 0 (the control); rows 1 and 3 striped and 0, 2, 4 not; a
table's row striped behind its cells; a chosen odd row not striped; a
row with its own fill keeping it; `stripe` 2 the even rows; 3 refused;
a read-only memo focused by a tap, moved, selected, Ctrl-C a COPY;
**ten editing keys and typing leaving the text as it was and saying
nothing**, and the open memo's typing and PASTE the control;
`wsk_ui_paste` refused, and open, accepted; Tab walking despite
`tabkey`; a read-only field's Enter still ENTER; the flag refused on a
button. The palette gate: white on the stripe 11.45:1, the stripe 52.8
ΔE from the choice — both failing on a background the choice's colour
(the control). In the picture (`striped.ppm`): row 1 in the stripe,
rows 0, 2, 4 not, row 3 in the choice's fill — looked at.

## 5ao. A form's three small words — `default`, `secret`, `hint` (2026-11-18), written before its code

The next three of `ui-backend-gap.md`'s gaps, together because each is a
bit on a field or a button and they meet in one place — a login form: a
name with a hint, a password, and an OK that Enter presses. gBASIC's
words are Qt's `default`, `echoMode` Password and `placeholderText`.

1. **`flags`, a byte on the widget** — the last byte of padding, after
   `off`; a widget is still 64 bytes. `WSK_DEFAULT` (1) on a button,
   `WSK_SECRET` (2) on a field, `WSK_HINT` (4) on a field or a memo.
   **Anywhere else the check refuses it** (`WSK_E_KIND`): a flag that
   silently did nothing would be a form that looks right and is not.
2. **`default` — the button Enter presses.** Enter in a single-line
   field still says ENTER, and then, if the tree with the keys (an open
   dialog, else the window) has a default button that is not off, it
   says CLICK on it as a press would — the first in declaration order,
   not inside a list. Enter with nothing focused does the same. Enter on
   a focused button is still that button's, in a memo still a new line,
   on a list still its row, on a check still its toggle. **Drawn by
   shape, not colour (D24)**: a one-pixel frame in the ink at the
   button's edge, outside where focus's ring goes (inset two), so a
   default button with the focus shows both.
3. **`secret` — a password field.** Each character drawn as one `*`
   (ASCII, so every host draws it; one column each, so caret, view and
   selection land where they did). **Its text never leaves it**: Ctrl-C
   and Ctrl-X copy and cut nothing, and are not the program's either —
   a shortcut must not be a way round; word moves and a double-click
   treat it as one word, since word ends would say where its spaces
   are. What it may hold is what a field may hold, as before.
4. **`hint` — what goes there, while nothing does.** A field or memo
   whose buffer is empty draws the widget's own `text` (31 characters)
   in its ink half way to the well, from the first column; the caret,
   when focused, is drawn over its start. **It has a buffer or it is
   refused**: without one, the field's text is its content. The faint
   ink must still read — white half way to the well is ~5:1, above
   WCAG's 4.5 (a hint is not exempt as a disabled part is), and the
   palette audit gains the pair.
5. **Byte for byte as before** with `flags` 0 — every earlier output.

Profiles: `default`'s Enter is the toolkit's (`WSK_NO_INPUT` drops it,
and the frame with it); `secret` and `hint` are the field's and memo's.
No new switch unless the bytes ask for one.

Done when: each flag on the wrong kind refused, and on the right one
not; a secret field drawn as stars and never its characters, the caret
and a selection in the same places as an open field's, Ctrl-C giving no
COPY and Ctrl-X cutting nothing (the control: an open field's do);
Ctrl-Left and a double-click taking the whole; a hint drawn faint while
empty and gone after one character, in a field and a memo, with the
caret over it focused; Enter in a field giving ENTER then CLICK on the
default button, in a dialog the dialog's, none when it is off, none when
there is no default (the control); Enter with nothing focused; Enter on
another focused button that button's; the frame drawn and not without
the flag; the bytes measured; the picture through RV-9's rasteriser.

**What it came to** (2026-11-18): as written. Every earlier output is
byte-identical (the 47, and all 1,276 earlier checks unchanged).

- **The frame and the ring are one function now** (`wsk__frame`: an
  inset and a thickness; the ring is 2 and 2, the default 0 and 1), and
  the marker's half-way colour became `wsk__half`, which the hint shares
  — the marker pictures unchanged.
- **Enter** reaches the default through one out-of-line function, from
  two places: a single-line field after its ENTER, and the key with
  nothing focused. The walk is the Tab walk's shape: depth first, the
  open dialog's tree if there is one, not into a list, an off part
  passed. A focused button, check, list or memo keeps Enter as before.
- **A secret's Ctrl-C and Ctrl-X are used and do nothing** even with no
  clipboard given (`ui.clip` 0), so the chord never reaches the
  program; Ctrl-Left/Right and Ctrl-Backspace/Delete go to its ends,
  and a double-click (or triple) takes all of it.
- **Stars are sent 32 at a time** from one literal, each run its own
  `<text>` at its column — no buffer, no table.
- In the picture, a hint's thin glyphs never land on its exact colour;
  the check measures the brightest pixel instead (31 of 63 green, the
  hint's own 33; the stars 53).

**Measured** (`module_nest`, RISC-V `-Os`): **+688 bytes at the default,
+700 at `WSK_PANEL`**; no new switch. Stack: `wsk__item` 320 → 336, so
16 bytes a level of nesting (the deepest chain 2,544 against 2,528). No
libc, no `.data`.

**38 checks** (1,276 → 1,314): in `test.c`, 32 — each flag refused on
the wrong kind, an unknown flag refused, a hint with no buffer refused;
the hint faint in a field and a memo, gone without the flag (the
control) and after one character, shown focused with the caret at its
start; nine stars for nine characters and **the document otherwise
byte for byte an open field's** — caret, selection and all; Ctrl-C and
Ctrl-X: nothing, and in an open field a COPY (the control); Ctrl-Left
and a double-click the whole, open a word; Enter: ENTER then CLICK on
OK, ENTER alone with no default and with the default off, a memo's new
line, Cancel's own click when Tab focused it, OK with nothing focused,
and the dialog's Yes rather than the window's OK; the frame, and none
without the flag. The palette audit gains the hint on the well (5.29:1,
and 1.89 on a pale well, the control). In the picture (`form.ppm`): the
hint never brighter than its ink, stars brighter than any hint, OK's
top row in the ink across its width and Cancel's not — looked at.

## 5an. A part that is off — `enabled` (2026-11-18), written before its code

The first of `ui-backend-gap.md`'s small gaps: gBASIC's `enabled` — Qt's
`setEnabled(false)` — on any part. whisker has no way to say "this is here
but not now": a Save button that cannot save yet, a field locked until a
box is ticked. Chosen first of the six because every form has one and
because it touches the most paths (drawing, the pointer, Tab, keys), so
the others build on it.

1. **`off`, a byte on the widget** — in the padding after `weight`, so a
   widget is still 64 bytes and every panel in flash the same. A program
   that changes it at run time keeps its widgets in RAM, as a retained
   model does; a panel in flash says it once.
2. **Off goes down a branch**: a stack widget that is off makes
   everything under it off, as Qt's does — a form disabled is one byte.
   whisker carries it into the copies it lays children out in, as it
   carries a header or a clip.
3. **Drawn faint, by lightness and not by hue alone (D24)**: its fill
   and its ink each halved toward the tree's background, so a faint
   button is still the button's colour, only nearer the ground — the
   palette audit's rule holds, and nothing new needs a colour.
4. **Not pressed, not focused, not typed into**: a press on it gives no
   held mark, no click, no focus — and a drag that starts there still
   scrolls the list it is in; Tab passes over it; Enter does not press
   it; a check does not toggle; a field or memo that is off takes no
   keys, even if it held the focus when it went off. `wsk_hit` still
   names it — it is there, and a tooltip may say why it is off.
5. **Byte for byte as before** for every widget with `off` 0 — every
   earlier output is the control.

Done when: a button, a check, a field, a memo and a list row drawn faint
(rectangles and text, by their colours); a press and release on each:
nothing — no held mark, no CLICK, no CHANGE, no focus — with the same on
the widget turned back on as the control; a disabled stack's children
all faint and all inert; Tab past a disabled field to the next;
typing into a focused field after it was turned off: refused; a drag
begun on a disabled row still scrolling its list; `wsk_hit` naming it;
the bytes measured; the picture through RV-9's rasteriser.

**What it came to** (2026-11-18): as written — and a defect it would have
shipped, caught by the byte-identical comparison.

- **`wsk_clone` copied a widget field by field, and not the new byte**,
  so a cloned widget was off by whatever the stack held: five earlier
  outputs came out with faint groups no one asked for (the profile
  documents, the field pictures). Every RV-9 module clones its panel
  into RAM, so a board would have shown random disabled parts. Fixed;
  the 47 earlier outputs are byte-identical again.
- **The fade is every profile's now** — `wfade`, `wbg` and `wsk__fade`
  were the world's (§5q) and are moved out of `WSK_NO_WORLD`; a child
  copy carries the fade in every build, and the widget's own explicit
  colours pass through it at the dozen places they are drawn (a no-op
  with no fade). An off part is drawn through a faded copy of its tree,
  in a group carrying the faded ink, by an out-of-line function — its
  tree copy byte by byte, since `c = *t` is a `memcpy` to gcc at `-Os`
  and the module link refused it.
- **Input**: a press on an off part is a press on nothing (a drag still
  finds its scroller); Tab's walker passes over off parts; Enter, a
  list's keys and typing ask `wsk__focus_off`, which finds the focused
  widget from the root (an open dialog first); `wsk_ui_focus` refuses
  an off part. A right-click on one still says MENU, and hover and
  `wsk_hit` name it: it is there.

**Measured** (`module_nest`, RISC-V `-Os`): **+944 bytes at the default,
+1,152 at `WSK_PANEL`** (which had no fade at all before). Stack: each
level of nesting costs 16 bytes more on the ordinary path (`wsk__items`
32, `wsk__item` 320, against 336 before); where an off part is being
drawn, that level costs 256 more for its faded tree — the deepest chain
the analysis reports, 2,528 against 2,256, is that path. No libc, no
`.data`.

**26 checks** (1,250 → 1,276): drawn — a group in the faint ink and the
box in the faint accent, and with nothing off, neither (the control);
Save off, pressed and released: no held mark, no CLICK, and on again a
CLICK; a check off: no CHANGE, on: ticked; `wsk_hit` naming it either
way; a field off: not focused by a tap, refused by `wsk_ui_focus`, and
on again focusable; **turned off while it has the keys: typing does not
reach it**, on again it does; Tab past an off field to the next, and to
it when on; a stack off: the button inside faint and inert, and on, it
clicks; a list row off: not chosen, nothing said, **while a drag begun
on it still scrolls**; on, chosen; the window checking throughout. In the
picture (`off.ppm`): Save in the accent with bright text, Open in the
faint accent with none of the full one and no bright text — looked at.

Found on the way, in §5am's test: a screenshot asked of the client
before its window opened met `SIGUSR1`'s default, which kills — one run
in three. The client ignores the signal until its window's handler
takes over, and the tests ask again until the file comes (five runs
clean).

## 5am. The wire on one stream — SSH by itself, a screen that says what it draws, a program that dials (2026-11-18), written before its code

§5al's first increment needs a tunnel set up by hand, and the wire's HTTP
shape is why: a stream one way and a short POST per batch the other, so
SSH must forward a *port*. Matthew chose **SSH first, both directions**;
this makes both easy.

1. **The wire on one two-way stream** (`docs/wire.md` §8). A screen
   opens a byte stream to the program and sends one line first:
   `WHISKER 1 v=<viewer> caps=<n>`; after it, both sides send **lines**
   — the program its stream messages exactly as §2 (no `data: `, no blank
   line), the screen its event lines exactly as §3, prefixed `w<n> ` for
   a window other than 0. **The connection is the seat**: no `s`, no
   `g`, nothing to forge. The browser host takes it on its own port, told
   apart from HTTP by that first word; a browser keeps HTTP.
2. **SSH carries it with nothing installed**: `ssh -W 127.0.0.1:<port>
   you@host` is OpenSSH's own stdio forwarding — the session's input and
   output joined to a port on the far side. So **`whisker-client --ssh
   you@host [port] [viewer]`** runs that and speaks the wire on its
   pipes: one command, no tunnel, no port opened anywhere but on the far
   machine's loopback. (An SSH server without forwarding — RV-9's — would
   need a relay run as the session's command; named, not built.)
3. **A screen says what it draws**: `caps=` in the first line, or `?c=`
   on an HTTP stream. The host keeps it per seat; **`wh_seat_caps(seat)`**
   in the contract answers it (or the host's own claim, for a screen that
   says nothing), and `wh_caps()` becomes **what every connected screen
   can draw** — for a program without seats. `WHISKER_CAPS`, §5al's
   stopgap, stays only as a ceiling. The code editor gives each seat its
   screen's capabilities: **a browser and the native client on one
   document, one drawing é and the other a marker for it.**
4. **A program dials a screen**: `WHISKER_DISPLAY=host:port` — the
   program, besides listening, connects out to that screen, which answers
   with its first line, and from there it is a seat like any other.
   `whisker-client --listen [port]` is a screen that waits for programs,
   **several at once**, each its own windows — the seat of a whisker
   desktop. Across machines it is SSH's reverse forwarding: `ssh -R
   9100:127.0.0.1:9100 you@server`, then on the server
   `WHISKER_DISPLAY=127.0.0.1:9100 program`. **The display going away
   leaves the program running**, and it dials again every three seconds,
   so a display that comes back gets it back — a viewer returning, by
   another door.

Done when: the duplex line, its window prefix, and a seat per
connection; a forged `s=`/`g=` meaningless there (the control: the
connection is the seat); `whisker-client --ssh` showing the editor
through a real OpenSSH session with no tunnel, its pixels the editor's
own; two screens on one editor declaring different capabilities, a file
with é — the browser's seat sent é, the client's sent a marker, and
neither sent the other's; a program with `WHISKER_DISPLAY` appearing in
a `--listen` client through a real reverse tunnel; the client closed and
the program still running; the client back and the program back in it.

**What it came to** (2026-11-18): as written. `docs/wire.md` §8 is the
contract. In the browser host every message to a screen now goes through
one emitter that writes either form; a connection that opens with
`WHISKER ` is taken off the HTTP path and made a seat by the same code
that makes a stream one; its lines are events with an optional `w<n> `.
`wh_seat_caps(seat)` joins the contract; `wh_caps()` is now what every
screen here draws. The dialling is in the host's poll: every three
seconds, if no connection it made is alive, it connects to
`WHISKER_DISPLAY` and waits for the screen's first line. **The code
editor gives each seat its own screen's capabilities.**

`whisker-client` was rewritten around one stream: a socket it dials, the
pipes of an `ssh -W` it runs (with `WHISKER_SSH_OPTS` for the session's
options), or sockets programs dial to it under `--listen` — up to eight
programs at once, each its own windows, beside a small window of the
client's own that whisker draws: where it listens, how many it shows. It
no longer speaks HTTP at all; §5al's 27 checks pass on it unchanged.

**Checked through real OpenSSH** (`host/web/duplex.py`, 14; the Linux
suite 123): `--ssh` shows the editor with nothing but `ssh -W`, **its
frame the editor's own window's to the byte**; a page-like screen and the
native client on one file holding `café` — **the page sent the é, the
client a marker and never the é**, at once; **a POST naming the client's
seat with its very generation is dropped** (taken out, the check fails:
run), and its own line moves it; a program with `WHISKER_DISPLAY` reaches
a `--listen` client through **`ssh -R`**; the client closed, the program
runs on; the client back, **the program dials again within three seconds
and is shown again**.

**Not done**: a relay for an SSH server without forwarding (RV-9's); the
client's saved places; a token for pages on a network; the program's
window title for its first window (the client titles it itself).

## 5al. Running remotely — a client for any whisker program (2026-11-17), written before its code

D25: a program keeps its own window, **and** a client can show it from
elsewhere — *"similar to Xorg or RDP but better"*. Most of it exists: the
browser host already is a program serving its window over a socket —
SVG documents (or changed bands) out as Server-Sent Events, points, keys
and text in as POSTed lines — with seats (§5ab), windows (§5af) and the
clipboard (§5s) in the protocol. What is missing is a native client, the
protocol as a written contract, and security.

**Better than X or RDP, measurably, not by claim**: X sends drawing calls
a client must interpret with the server's fonts and extensions, RDP sends
pixels; whisker sends **what the window is** — a few kilobytes of SVG for
a whole screen, a band for a change — and the browser, a phone or a
native client draws it at its own resolution. Not better yet: no
encryption, no compression, and a native client draws only what RV-9's
rasteriser draws (no images; ASCII until §5at's font, 2026-11-20).

1. **The wire, written down** (`docs/wire.md`): every message each way,
   as the browser host speaks it today — the contract both clients read
   and any host serves. Nothing changes but that it is fixed and named;
   the web suites are its tests.
2. **A secret on every connection — before anything goes remote.** The
   host makes a random token at start and prints the address with it
   (`http://host:8090/?k=…`); the page carries it on its stream and its
   posts, a client is given it; anything without it is refused before
   it is read. **Default: listen on this machine only**; listening on
   the network is asked for (`WHISKER_LISTEN`). Encryption is not this
   step: an SSH tunnel gives it today (`ssh -L 8090:localhost:8090`),
   and TLS waits on a library choice (D23).
3. **`whisker-client`**, native: an SDL window (the desktop host's code),
   a socket, the documents drawn by RV-9's rasteriser as the desktop host
   draws them, input sent as the page sends it; seats, extra windows and
   the clipboard as the page handles them. **Tested by identity**: a
   program drawn by its own SDL window and the same program drawn
   through the client — the same documents into the same rasteriser —
   must give the **same pixels**.
4. **What a screen can draw, per screen.** Today the browser host tells
   a program it draws UTF-8 and images, which the native client cannot.
   A screen says what it draws when it connects; the host answers a
   program the most every connected screen can (`wh_caps`), and a
   program asks again when one joins.
5. Then the Windows and macOS builds of both (§ the porting notes in the
   conversation of 2026-11-17: five POSIX calls, an icon resource, DPI on
   Windows; Retina, Cmd as Ctrl and a bundle on macOS).

Done when — for steps 1 to 3, the first increment: the contract
written; a request without the token refused and one with it served (the
control); the host on this machine only unless told; the client showing
the code editor running in another process, typed into and scrolled;
its pixels equal to the editor's own window's; the browser still a
client, the token carried.

**Revised the same day, with Matthew** (the architecture page,
`docs/architecture.html`): **SSH first**, as the lock and the tunnel —
never the user list; **either side may dial**; a program **runs once and
each connection is a seat** (attach, not launch); **detaching keeps it
running**; who a viewer is, the program's (D24, D25). So the token waits
behind SSH: on a network a page is opened on purpose (`WHISKER_LISTEN`).

### What the first increment came to (2026-11-18)

Matthew: *"Document the browser wire protocol, then show the existing
editor through the native client over an SSH tunnel. Keep the application
process running when the viewer detaches. Reconnect and verify the unsaved
edit is still there. For the two-viewer test, verify that each viewer's
input reaches only its assigned seat. Specify separately whether caret,
scroll position, and focus follow a returning viewer or start fresh."*

- **The wire**, `docs/wire.md`: every request, every stream message and
  every event line, as the browser host speaks them — checked against its
  code — with seats, windows, the clipboard, and what is not there yet.
- **`whisker-client`** (`host/linux/client.c`, `run.sh --client
  [host:]port [viewer]`): the desktop host's own window and RV-9's
  rasteriser, a socket behind them instead of a program. It reads the
  stream, draws each document into the right window's rows, opens and
  closes windows, takes copies, and posts its input in batches, `Y` every
  two seconds; closing it **detaches**. 70 KB.
- **A viewer's name**, `?v=` on the stream and **`wh_who(seat)`** in the
  host contract: a claim the program may use to give back what was a
  viewer's, never to grant anything. The page keeps one per tab
  (`sessionStorage`); the SDL host has one seat and answers "".
- **The browser host listens on this machine only** unless
  `WHISKER_LISTEN` says otherwise — so **a phone now needs
  `WHISKER_LISTEN=0.0.0.0`** — and takes `WHISKER_CAPS` (§5al step 4's
  stopgap) for screens that draw less than a browser.
- **The code editor serves a seat per viewer.** Shared: the text, its
  colours, breakpoints, the output pane, the file and its encoding, and
  **undo** (Ctrl-Z undoes the last edit, whoever made it). Each viewer's
  own: a window tree, a toolkit, caret and selection, view, divider,
  file dialog and status line. An edit by one moves every other viewer's
  caret and view with the text — and the kept caret and view of viewers
  who are away. One file dialog's chatter goes to stdout, not to
  everyone's Output. In its own SDL window there is one seat, 0.

**A returning viewer — each specified separately**, by the name they
connect under:

| | follows them, or fresh? | |
|---|---|---|
| **caret** | **follows** | where they left it, **moved by others' edits while they were away** (an insertion before it moves it on; a deletion around it brings it to the deletion's start), always between characters, clamped to the text |
| **selection** | fresh | dropped: a span chosen an hour ago is rarely what a person means to act on |
| **scroll position** | **follows** | the line that was at the top, **moved by lines others added or removed above it**, clamped; if the caret is then out of sight, the view moves only enough to show it |
| **focus** | **fresh** | the code has the keys; **a dialog or menu they left open is gone** — the folder it showed may have changed, and coming back into half a dialog is confusing |
| the document | — | is the program's, not the viewer's: **unsaved edits are there for everyone**, whoever comes back and whenever |

A viewer with no name, or a new one, starts fresh in everything.

**Checked through real OpenSSH** (`host/web/remote.py`, 27, in the Linux
suite, 109): a private `sshd` on `127.0.0.1` with throwaway keys — nothing
of the person's touched — the editor served on this machine only (and
**refused from the network address**), a tunnel by key, clients through
it as "alice" and "bob":

- alice's first frame **equals the editor's own SDL window, every one of
  1,843,216 bytes** — the same documents into the same rasteriser;
- alice types `QQQ`, Enter, Page Down, opens the file dialog, and closes
  her client: **the editor goes on running**, keeping caret 308 and line
  20 at the top;
- bob joins and puts a line `BB` at the very top;
- alice comes back: **caret 311 (+3, bob's `BB\n`) and line 21 at the top
  (+1)**, drawn so; **no dialog**, and what she types goes into the code
  at her caret; Ctrl-Home shows **both unsaved edits**, hers and bob's;
- **two viewers**: alice's Down moves her caret and **bob's window is
  sent nothing**; bob's Down moves his and alice's is sent nothing (the
  control); bob types and alice's window is redrawn — the document is
  both of theirs — with her caret where it was; **a post naming bob's
  seat with the wrong generation is dropped**;
- both detach; the editor still runs.

Found on the way: the test itself, twice — the served editor was given
a different path from the SDL one, and the Output pane prints the path,
so the frames differed for that alone; and a comment pasted into a line
had silenced the editor's stdout. And two older tests (`docsize.py`,
`editorfiles.py`) spoke the seatless protocol — posts naming no seat,
which a seated program rightly drops — and missed the `S` message glued
to the response's headers; both now read their seat and post with it.

**Not done**: the program dialling a screen (`WHISKER_DISPLAY`); a
screen saying what it draws (step 4); a token for pages; Windows and
macOS; saved connections in the client (it is given its address).

## 5ak. Page Up and Page Down, and a desktop window that behaves (2026-11-17), written before its code

Matthew, using the SDL window: *"every time I open it, it's opened but
without focus. i tab over to it"*; *"the icon in the upper left of the
window looks like the xorg default"*; *"page up/down is not working
yet"* — and: *"I don't know if this little local window will be the
beginnings of the standard client or not but if so then we might want to
make it a little nicer."* It is: every whisker program on a desktop runs
in it, and a gBASIC backend will (D23). So it should behave like an
application.

1. **Page Up and Page Down are whisker's** (`WSK_KEY_PAGEUP`,
   `WSK_KEY_PAGEDOWN`; the hosts pass them as they pass Up and Down):
   - **in a memo or source**, the caret moves a page — as many lines
     as the memo shows — keeping its column (§5ai's rule through a
     tab), and **the view moves by the same page**, so the caret keeps
     its place on the screen, as every editor does; at either end the
     view stops and the caret goes to the first or last line. **Shift**
     extends the selection (§5s), as with Up and Down.
   - **in a selecting list that is a Tab stop** (§5z), the choice moves
     by the rows the list shows, and the list follows it.
   - elsewhere they do nothing, as Up and Down do there — a named key
     no widget used is not reported; only a chord is (§5s). *(Written
     first as "the program's"; a probe showed named keys are not, and
     the rule stays one rule.)*
   Ctrl-Page Up/Down are not used: a browser keeps them for its tabs.
2. **The window takes focus when it opens.** The SDL host raises it and
   asks for input focus after creating it, so typing goes to it without a
   click. A window manager may still refuse (focus-stealing prevention);
   the host asks, it cannot insist.
3. **whisker's icon**, not the X server's: drawn in code at startup —
   no file to ship (D23) — and set on every SDL window; the window class
   `whisker`, so a desktop groups and names it. The same mark as the
   browser page's favicon, an inline SVG. A program may set its own
   later; this is the default.

Done when: Page Down and Up in a memo by its visible lines, the view
moving with the caret, clamped at both ends, a column through a tab
kept, Shift selecting; in a list, the choice by its visible rows;
nothing elsewhere (the control: a focused one-line field's caret
unmoved); the hosts mapping both keys;
SDL: the window raised and given focus, an icon set (asked of SDL in the
self-test), the class named; the page's favicon; the icon looked at.

**What it came to** (2026-11-17): as written, with the one correction
above (named keys elsewhere do nothing). **9 checks** (1,241 → 1,250):
a memo showing 6 of 30 lines — Page Down from line 2 column 3 to line 8
with the view at 6, on to the last line with the view at the last page,
Page Up a page back with both, to the first line and the top with the
column still 3, Shift-Page Down selecting a page from where the caret
was; a one-line field's caret unmoved (the control); a list showing 6
of 20 rows — Page Down from row 0 to row 6, SELECT, scrolled to it; on
to the last; Page Up to the first and the list's top. The SDL self-test
(82): **an icon set on the window**, and its pixels what they say — a
corner see-through, the body whisker's blue, the nose orange, a whisker
white — written out at four times size and looked at. The page (web
184): **the same icon as its favicon**, an inline SVG that parses; its
key table passing Page Up and Down, Shift kept with them. Every earlier
output — 47 files — byte-identical.

**Not measured, and cannot be here**: that the window takes focus. The
self-test runs SDL's dummy driver, which has no window manager to ask;
the host raises the window and asks for input focus, and whether a
desktop grants it is Matthew's to see. Likewise the window class
(`SDL_VIDEO_X11_WMCLASS=whisker`, unless set already) is X11's to show.

## 5aj. What a file holds that a memo cannot draw (2026-11-16)

Matthew, after §5ai: *"The web and local window both load files...
nicely except where unsupported characters are involved."* Measured
(a memo holding one of each, checked with each host's capabilities):
**both** hosts refused CRLF line endings, a lone CR, Latin-1 bytes, and
control characters — form feed, Escape, NUL, DEL; **the SDL window**
refused every character beyond ASCII as well (é, box drawing, a BOM,
emoji, CJK, combining accents), which the browser drew. And one such
character refused the whole file. Matthew chose: the line endings first,
then markers.

### Step 1 — line endings and encoding are the program's (built)

whisker reads no files; a program that opens one into a memo says what
it was and writes it back the way it came. `host/linux/textfile.h`,
used by the code editor:

- **Line endings** converted only when **consistent** — every one
  `\r\n`, or every one a lone `\r`; the memo edits `\n`, the save writes
  the file's own. **Mixed endings are left exactly as they are**:
  converting would lose which line had which.
- **Encoding**: valid UTF-8 kept; **anything else read as Latin-1**,
  where every byte is a character, decoded to UTF-8 to edit and encoded
  back on save — and **a save refused, never written lossily**, if text
  typed since has a character Latin-1 cannot hold.
- The status line names what is not UTF-8 with `\n`: `CRLF`, `CR`,
  `Latin-1`.

Qt converts on load as well; what it does not do is remember. A gBASIC
backend will do the same at its own seam.

**What step 1 came to**: 13 checks of `textfile.h` (`textfiletest.c`,
in the Linux suite): each kind in and back out byte for byte — CRLF, CR,
LF, none, a last line without one, UTF-8, Latin-1 (`\xa9` and `\xb0`,
which UTF-8 would take for continuation bytes, kept), Latin-1 with CRLF
— and the controls: two mixed files left alone, a Latin-1 file given a
euro sign refused with nothing written, a Latin-1 file too large once
decoded refused untouched. The code editor opens the tab-indented file
**with Windows line endings in both hosts** (the Linux suite; in the
browser `tabfile.py`, its pieces at their columns), and **a Latin-1 file
with CRLF in the browser**, "café" decoded; built as it was before, it
refuses the CRLF file — the control, run. The SDL window still refuses
the decoded é: that is step 2.

### Step 2 — markers, written before its code

D8 refuses what cannot be drawn, never substituting; right for a label,
too strict for an editor showing someone's file. So **in a memo and a
source only**:

1. **A character the host cannot draw is drawn as a marker** — a small
   filled box in its one column, in the widget's ink faded toward the
   field's well. What can be drawn is whisker's existing rule: printable
   ASCII; beyond it with `WSK_CAP_UTF8`; `<` `>` `&` with
   `WSK_CAP_ENTITY`. A marker stands for: a control character (other
   than `\n` and `\t`, and not NUL), and on a host without UTF-8 every
   character beyond ASCII — **one marker per character**, not per byte.
2. **The buffer is exact.** Nothing is replaced: a save writes what was
   read, the caret steps over a marked character as one, a selection
   holds its bytes, a copy copies them.
3. **Still refused**: malformed UTF-8 (the program decodes, step 1); a
   NUL, which ends a C string; and everything undrawable in a label, a
   button or a one-line field, as before — D8 unchanged for them.
4. Typing and pasting into a memo take what a file may hold, markers
   and all, so a copy pasted back is not refused.
5. **Byte for byte as before** for a row with nothing to mark.
6. A switch, `WSK_NO_UNDRAWN`: refused as before.

Not this step: **characters two columns wide** (CJK, emoji) and
**combining marks** (zero) are drawn by the browser but counted one
column each, so a caret after one drifts — a width table, step 3; and
**a desktop font beyond ASCII**, with D23's rasteriser (§5at, 2026-11-20).

Done when: each of the measured characters checks and draws in a memo
on a host without UTF-8 — a marker at its column, the text around it
where it was; one marker for a two-byte character; the caret stepping
over it; its bytes kept through a save's round trip; malformed UTF-8 and
NUL still refused; a label with a control character still refused (the
control); the picture through RV-9's rasteriser; the code editor opening
a file with é in the SDL window.

**What step 2 came to** (2026-11-16): as written — and a bug older than
it, found by looking at its picture.

- **`/w0` drops a `<text>`'s leading spaces.** The markers picture drew
  "café ok" as "caf■ok": the piece " ok" after the marker lost its
  space. Measured on purpose next: **a plain memo line indented with
  spaces has always drawn at column 0 on RV-9** (§5o onward), and a
  piece after a tab (§5ai) was a column short — §5ai's checks read the
  x written, which was right, not the pixels. Spaces *inside* a line
  were kept. The browser keeps all of them (its page sets `white-space:
  pre`). The code editor never showed it, because a `source`'s colour
  runs already placed each piece past its spaces. **Now no `<text>` is
  sent opening with spaces, in a memo or a one-line field**: the piece
  is placed past them, as a colour run is. Labels are left — they may
  be centred. No earlier output had such a line, so all 47 stay
  byte-identical.
- The marker is a box `adv − 2` wide and half the font high, a quarter
  down, in the ink halved toward the well (`#818487` for the defaults).
- **Bytes** (the memo module, RISC-V `-Os`): +368 default, +352
  `WSK_PANEL` over §5ai; `WSK_NO_UNDRAWN` gives back 46 and 42 — the
  rest is the space fix and the row drawing every build keeps.

**23 checks** (1,218 → 1,241), and **two rebaselined on purpose**: a
`source` holding `<` and `&` on a host without entities now checks,
drawing two markers and neither character raw nor escaped; and typing
`>` into one there is taken. The rest: ten characters the SDL window
cannot draw — a lone CR, Escape, form feed, DEL, é, a byte-order mark,
box drawing, an emoji, CJK, a combining accent — each checks and is
**one marker in its column**, "ab" at 0 and "cd" at 3 around it,
whatever its bytes; the character kept in the buffer and absent from the
document; with `WSK_CAP_UTF8` "café" drawn as text, no marker (the
control); Right over a marked é one step, Backspace takes it whole;
still refused — malformed UTF-8, a NUL, Escape or é in a one-line field,
Escape in a label (the controls: D8 unchanged for them); Escape pasted
into a memo taken, into a field refused; a line indented four spaces
sent as "four" at column 4; " ok" after a marker at 5; " x" after a tab
at 9; a field's "  hi" sent past its spaces. In the picture
(`markers.ppm`, RV-9's rasteriser): the faint colour in the é's and the
Escape's columns, none in the space beside; that space kept and "ok"
after it; the indented line's first four columns empty and its text
from column 4 — both lost before. The code editor opens a file with é
and an Escape, and a Latin-1 file, in the SDL window (the Linux suite,
80); HEAD before this refused both — the control, run.

## 5ai. Tab characters (2026-11-16), written before its code

Matthew chose it from `ui-backend-gap.md` §8, where it was measured: a
memo holding `"a\tb"` is refused (`WSK_E_TEXT`) and the whole window
will not draw — so no file with a tab in it can be opened in a `source`
or a `memo`, and gBASIC's `tab_width` has nothing to set. The first gap
a real program meets.

1. **A tab is a byte in the buffer and stays one.** What a file had, it
   has when it is saved; whisker never rewrites it as spaces.
2. **Drawn, it reaches the next tab stop**: a stop every `tab` columns
   (`wsk_buf_t.tab`; 0, the zeroed default, means 8), counted from the
   start of the row as drawn. Nothing is drawn for the tab itself — the
   text after it is a `<text>` of its own at its column, as a colour run
   already is (§5v), so no substrate is asked to draw a tab or to keep
   spaces.
3. **Everything that turns bytes into columns turns a tab the same
   way** — two helpers, used by all of them: the caret's column; **a
   click inside a tab's width lands on its nearer edge**; Up and Down
   keep a column, and **a column inside a tab lands before it**; a
   selected tab's box is its whole width; colour runs; the sideways
   view; and wrapping (§5u), where **a tab never splits** — a row breaks
   before a tab that would cross the width, as before a word. Ctrl-arrow
   word moves (§5w) treat a tab as a space.
4. **Where a tab may be: a memo's and a source's buffer**, as `\n` may.
   A one-line field, a label, a button refuse one as before
   (`WSK_E_TEXT`), as they refuse a line break: nothing in them has
   columns to stop at. A paste into a field with a tab in it is refused
   whole (D8), as a line break is.
5. **Typing one**: `wsk_buf_t.tabkey` set, **Tab inserts a tab** in that
   field — a code editor's habit and Qt's default for a text edit — and
   Shift-Tab still walks focus back; unset (the zeroed default), Tab
   walks focus as it always has. The code editor sets it.
6. **A buffer with no tab draws byte for byte what it drew** — the
   helpers count a character one column, as `wsk__chars` did, and a row
   with no tab is one `<text>` as before. Every earlier output is the
   control.
7. **Profile (§7)**: in the default and in `WSK_PANEL`, which keeps the
   memo — a note typed on the P4 may hold a tab pasted from elsewhere —
   unless its bytes say otherwise when measured; `WSK_MINIMAL` has no
   memo. Measured below.

Done when: a memo with tabs checks and draws, each piece at its column,
the tab drawing nothing; columns through a tab for the caret, a click
(each edge of a tab's width), Up and Down, a selection, colour runs and
the sideways view; a wrapped memo breaking before a tab, never in one;
`tab` 4 against 8; a tab refused in a field and in a paste into one, and
allowed in a paste into a memo; Tab inserting with `tabkey`, walking
without (the control); word moves over a tab; the picture through RV-9's
rasteriser; the code editor opening a file with tabs, in both hosts.

**What it came to** (2026-11-16): as written. Four helpers turn bytes into
columns along a row — the column after n bytes; the byte a column is in;
the boundary nearest a column; the bytes that fit a width — and every
memo path uses them: drawing, the caret, a click, Up and Down, a
selection's box, colour runs, the sideways view and wrapping. A row is
drawn as pieces between its tabs, each its own `<text>` at its column;
with no tab, the one `<text>` it was.

- **The first character drawn in a scrolled row is the first that
  starts at or after the view's left edge**, so a tab across that edge
  is passed over and nothing lands left of the memo. (A first try placed
  the row from where the tab began, which put text outside the field.)
- **A tab at a soft break is the break**, as a space is (§5u): the row
  ends before it and it is not drawn.
- **Bytes**: a memo module at `-Os` for RISC-V (draw and feed): **+882
  at the default, +746 at `WSK_PANEL`**. `WSK_NO_TABCHAR` gives back
  378 and 472 — with it the four helpers are the ones they generalise,
  and the rest is the row-relative arithmetic at the call sites, kept.
  The panel keeps tabs: a note on the P4 may hold one pasted from
  elsewhere. No libc, no `.data`, no absolute relocation.

**27 checks** (1,191 → 1,218), and one **deliberately rebaselined**:
"a memo holding a tab is refused" now checks, beside it a tab in a
one-line field still refused. The rest: drawn — each piece at its
column, after "a" to 8, a line's start to 8, after eight columns to 16,
no tab byte in the document; `tab` 4; the caret after a tab at column
8; **a click at columns 2..7 of a tab spanning 1..8 — 2, 3, 4 before
it, 5, 6, 7 after**; Up from column 3 into a tab, before it; Up from
column 10 to a 9-column line, its end, and Down keeping 9; a selected
tab seven columns wide; wrapping — a row breaking before a tab that
crosses, a tab that fits kept, and the control breaking at a space; the
sideways view starting inside a tab, the text after it three columns in
and nothing left of the field; colour runs at their columns across a
tab; a paste with a tab refused by a field and taken by a memo; Tab
walking without `tabkey` (the control), typing a tab with it, Shift-Tab
still walking; Ctrl-Right passing a tab as a space. In the picture
(`tabchars.ppm`, RV-9's rasteriser): no bright pixel across one tab's
width or two, text after each (25 and 18) — counted by brightness,
since a thin glyph rarely reaches its exact ink. The code editor sets
`tabkey`. **It opens a file indented with tabs** in the SDL window (the
Linux suite, 64) and in the browser (`host/web/tabfile.py`, 4; web
173); built against the header before this, it refuses the file and
exits — the control, run. Every earlier output — 47 files —
byte-identical.

## 5ah. Tabs (2026-11-16), written before its code

Matthew chose it after the third read: `tabs` and `tab` are the last two
of Studio's 25 `window` words whisker answers only by composition
(`window-gap.md` §8). What Studio does with them (gBASIC
`qt_gui_design.md` §0.8, §0.30 and its `which_tab`): **a tab per open
document**, whose **caption changes** — `* ` while unsaved — so a tab is
addressed by a **name**, never its caption; **closable** tabs, the close
asked for and the program deciding (a document may need saving); and
**STU-21's rule**: a right-click on a background tab, or its close
button, acts on *that* tab **without first switching to it**.

Measured before designing (a probe of the existing toolkit): a selecting
row of tab stacks already does most of it. A tap on a tab's caption is
CLICK then SELECT, the row's `sel` moved; a right-click on a background
tab is MENU naming that tab's row, `sel` untouched — STU-21 for nothing.
But **a tap on a background tab's close button is CLICK *and* SELECT**:
it switches first. So tabs are a header over the toolkit, as docking
is, and that header undoes the one wrong thing.

1. **`src/whisker_tabs.h`**, a fourth header in the chooser's and the
   dock's shape and under the same rules. The caller declares **tabs** —
   a name, a caption, a content tree in `nest`, closable or not — and
   the header builds **a tab set** in tree and string slots the program
   sets aside: a column of the **bar** and the **body**, the body the
   chosen tab's content. The program places the set where it likes —
   a stack widget naming the set's tree, as any nested tree is placed —
   so a window may hold several sets, and a docked pane may be one.
2. **The bar**: a row of the tabs in order, each its caption and, if
   closable, a close button; **the chosen tab drawn in the body's
   colour, joined to it**, the others a shade toward the trough the bar
   is drawn in. *(Changed by looking — see below: the chosen tab is
   drawn as a chosen row is.)* Too many tabs to fit, **the bar scrolls** (the wheel, a
   drag) and **the chosen tab is kept in view** when it is chosen. A
   caption is never cut (whisker's rule): a tab is as wide as its
   caption and its button.
3. **The bar at the top or the bottom** (Qt's `tabPosition`, which the
   gBASIC fixture tests at the bottom for a reason of its own).
4. **What happens, through `wsk_tabs_feed`**: a tab tapped is chosen
   (CHOSEN, the body swapped, the frame rebuilt); **a close button
   tapped asks** (`t->asked`, the tab's index; the current tab not
   changed — the switch the toolkit made is undone); a right-click on a
   tab is the program's MENU as it always was, and **`wsk_tabs_at(t,
   note)`** names the tab a note is about, so the menu acts on it.
5. **The program's**: `wsk_tabs_add` (at the end, or after the current),
   `wsk_tabs_remove` (the current removed, the one to its right is
   chosen, else the left — Qt's default), `wsk_tabs_choose`,
   `wsk_tabs_caption`, `wsk_tabs_current` — all by name.
6. **A demo**, `host/linux/tabs.c`: notes, a tab each — Ctrl-T a new
   one, typing marks it `* `, Ctrl-S "saves" it, a close button on an
   unsaved note asks first, a right-click on any tab offers Close, Close
   others — acting on that tab, never switching to it. Both hosts.

**Not in this step**: dragging a tab to reorder it (the grab of §5ag
makes it possible — step 2 if wanted); tabs at the sides; Ctrl-Tab
(neither host delivers it as a chord yet).

Done when: a set built, by the rectangles — the bar, each tab its
caption's width, the body the chosen tab's content; a tab tapped chosen
and its content shown; **a background tab's close button asking for it
with the current tab unchanged** (the toolkit's switch undone — fails on
the probe's behaviour); a right-click on a background tab named by
`wsk_tabs_at` and nothing switched; a caption changed; remove choosing
the right neighbour, then the left at the end, then none; twenty tabs
scrolling, the chosen kept in view; the bar at the bottom; the chosen
tab's colour the body's, in the picture through RV-9's rasteriser; in
Chrome, a tab chosen, a close asked and answered.

**What it came to** (2026-11-16): as written, **not a byte of
`whisker.h`**, with one thing changed by looking and one by the module
rules.

- **The chosen tab could not be told from the others.** Every check
  passed — the chosen tab's rectangle in the body's colour, the others
  half way to the trough — and in Chrome all three tabs looked alike:
  the default background and trough are a few steps apart, and the
  demo's body is a memo, drawn in its darker well, so "the body's
  colour" was not even the colour under the tab. **The chosen tab is
  drawn as a chosen row in a list is — `selfill`, §5m** — the others in
  the window's background on a bar in the trough. Whisker's one colour
  for "this one" now means it here too.
- **A tab moved along the array was a struct copy, which gcc made a
  `memcpy` call at `-Os`** — no libc in a module. Found compiling the
  header for RISC-V with the module flags and listing what it leaves
  undefined; moved a byte at a time now, as the headers zero. No
  `.data` or `.bss`, no absolute relocation, at -Os, -O2 and -O3.
- The redundant half of the undo: the rebuild already puts the bar's
  choice back from `cur`, so what keeps STU-21's rule is passing over
  the SELECT that came with a close button's CLICK — and the check on
  it fails with that taken out (five checks fail), where it had passed
  with only the redundant line taken out.

**29 checks** (1,152 → 1,181): a root too small (refused); three tabs,
names refused (used, empty, too long, no tree); the bar by its
rectangles, each tab its caption's width, a tab with no close button
narrower; the body the chosen tab's content and not another's; drawn,
three captions and two buttons, the chosen tab in `selfill` and another
in the background; a tab tapped, CHOSEN, the body swapped; **a
background tab's close button: ASKED, and the current tab unchanged**;
a right-click on a background tab, MENU, named by `wsk_tabs_at`,
nothing switched; a tap in the body, nothing (the control); a caption
marked unsaved, wider, its name the same; removing the chosen tab — the
right neighbour, then the left at the end, then none, the set still
checking; added after the current; twenty tabs, the nineteenth chosen
and the bar scrolled 1,054 to show it whole (fails with the view taken
out), the first chosen and back to 0; a focused field's focus dropped
when its tab is left; the bar at the bottom. In the picture
(`tabs.ppm`, RV-9's rasteriser): the chosen tab in `selfill`, the first
in the background with none of it. Every earlier output — 45 files —
byte-identical.

The demo, `host/linux/tabs.c` (`run.sh --tabs`, both hosts): notes, a
tab each; Ctrl-T, Ctrl-S, Ctrl-W; an unsaved note's close asks first; a
right-click offers Close and Close others. Started by the Linux suite
(63); `host/web/tabs.mjs` (12, web 168) finds the close buttons by
their colour along the bar, closes Note 2 from the background with
nothing chosen, is asked before an unsaved note goes, and from a
right-click on a background tab closes the others — never choosing it.
Looked at: the chosen tab orange, the menu hung from the tab.

**With this, all 25 of Studio's `window` words are answered directly**
(`window-gap.md` §8).

**Used by Matthew, 2026-11-16**: it works in both hosts — but in the
browser **Ctrl-W closed the browser's own tab**, and the three whisker
tabs in it. A browser keeps Ctrl-T, Ctrl-W and Ctrl-N (and their Shift
forms, and Ctrl-Tab) and never gives them to a page, whatever its
keydown handler does; the Chrome checks send keys to the page directly,
below where the browser takes those, so none could have seen it. So
**a program that binds one of those gives an Alt chord too**: the tabs
demo Alt-T and Alt-W, the code editor's scratch pad Alt-N, in both
hosts; `tabs.mjs` (13) and `code.mjs` use the Alt ones. The rule is the
program's, as every shortcut is (§5s) — whisker never sees a chord the
host was not given.

**Used by Matthew again, 2026-11-16, after the Alt chords**: works well
in both hosts.

## 5ag. Docking (2026-11-16), written before its code

Matthew chose it: the last of Studio's 25 `window` words whisker answered
only by composition (`window-gap.md` §8). gBASIC's Qt backend (its
`qt_gui_design.md` §0.30) says what it is: `docks right` an edge area of
the window, `dock name "Caption"` a pane in it — a name and a caption both,
since the name is what a program addresses and what a saved layout is
keyed by — the layout saved and restored, and `qt.dock(win, name)` to ask
which edge a pane is on. The interaction is a desktop's: **drag a pane by
its caption to another edge**.

1. **whisker: grabbing.** A tree may be marked **`grab`**: a press in it
   that moves past the slop **drags the tree itself** — `WSK_NOTE_GRAB`
   once, `WSK_NOTE_DRAG` with each move, **`WSK_NOTE_DROP`** on release,
   each naming the tree; the program reads the point from the event it
   fed. A press that does not move is what it always was (a button in the
   caption still clicks). Drag and drop in general, of which docking is
   the first use. `WSK_NO_GRAB`, in `WSK_MINIMAL` by its lack of input.
2. **`src/whisker_dock.h`**, a third header in the chooser's shape and
   under the same rules: the caller declares **panes** — a content tree in
   `nest`, a caption, a name, an area (left, right, top, bottom), a size —
   and a **centre** tree; the dock builds the window's frame from them in
   tree and string slots the program sets aside: the four edge areas
   around the centre, each with a divider (§5x) to resize it; within an
   area its panes one after another, divided too; each pane a caption row
   — its title and a close button — over its content. An empty area takes
   no room.
3. **Docking**: a caption dragged shows where it would go — a bar along
   the edge the pointer is nearest, within a quarter of the window — and
   dropped there the pane moves to that edge's end; dropped anywhere else
   it stays. Its close button hides it (`wsk_dock_show` brings it back).
   A divider dragged resizes an area, kept in the layout.
4. **The layout is the caller's** (D5): the panes' areas, orders, sizes and
   shown-or-not, read and written as one line of text by
   **`wsk_dock_save` / `wsk_dock_load`** — what gBASIC's base64 blob is to
   Qt, but readable — and **`wsk_dock_area(dock, name)`** the oracle.
5. **Floating** a pane into a window of its own (§5af) is step 2.
6. A demo, `host/linux/dock.c`: an editor in the centre, Files and Outline
   on the left, Output at the bottom — in both hosts.

Done when: the frame built from a layout, by the rectangles; a caption
dragged to each edge and dropped there, the drop bar shown on the way; a
drop in the middle changing nothing (the control); a button in a caption
still clicking; a pane closed and shown again; an area resized by its
divider; a layout saved, changed and loaded back to the same frame; in
Chrome, a pane dragged from the left to the right.

**What it came to** (2026-11-16): as written, with four things the code
found that the design had not said.

- **The dock sets aside one tree more** — `WSK_DOCK_TREES`, 6 + 2 ×
  `WSK_DOCK_MAX` — for the drop bar: a label draws no fill, a stack
  does, so the bar is a stack widget over an empty tree of its own.
  It runs between the top and bottom areas at a side, and across the
  window at the top or bottom.
- **Every slot is a tree, used or not**: `wsk_check` reads all of
  `nest`, and a slot no pane used was garbage until the build set it
  to an empty tree (found by a crash, before any check was written).
- **A side keeps room for its widest caption** — the title, the close
  button, the padding — or the caption row is refused (`WSK_E_FIT`);
  at 320 × 172 a fifth of the width (64) was narrower than "Files" and
  its ×. Clamped, never refused, as a divider is.
- **A pane may be shorter than what is in it only if it says so**: its
  content tree scrolls (`overflow = WSK_SCROLL`) or it is refused, as
  any stack is — whisker's rule (D18), not the dock's; the demo's lists
  scroll.

Grabbing is 304 bytes of RISC-V (`module_nest` at the default, with and
without `WSK_NO_GRAB`), and `WSK_PANEL` now leaves it out, as it leaves
out dividers. The frame is rebuilt whole on a change — a drop, a close,
the bar moving to another edge — and the program draws it whole; a drag
that stays near one edge changes nothing and draws nothing.

**43 checks** (1,069 → 1,112): the root too small for the dock's slots
and a centre inside them (refused), the frame by its rectangles, a grab
within the slop and past it, the bar following the pointer to the top,
into the middle (gone) and back, the drop; **a drop in the middle
leaving the layout's line unchanged** (the control); each edge in turn
and back; a click on a caption's × closing its pane and **the same ×
pressed and dragged grabbing instead**; a pane shown again where it
was; a divider dragged 100 px and the size kept through a rebuild; the
layout saved, changed, refused as junk, loaded back to the same frame,
and a line naming a pane the program has not passed over. In the
picture (`dock.ppm`, RV-9's rasteriser): the frame at the C5's size
under 4 KB, and the drop bar the right edge's height in the accent,
absent before. The demo, `host/linux/dock.c` (`run.sh --dock`, both
hosts), is started by the Linux suite (59); `host/web/dock.mjs` (8)
drags Files from the left to the right in headless Chrome, sees the bar
on the canvas on the way and the caption at the top right after (none
there before), and drops Outline in the middle as the control (web
146). Every earlier output — 34 files of the main suite — byte-identical.

### Step 2, written before its code (2026-11-16): floating

Matthew: "go ahead". A pane taken out of the frame into **a window of its
own** (§5af), and put back. Qt's gestures, because they are what a
person who has used a docked IDE will try: **a double-click on a caption
floats the pane; a double-click on the floating pane's caption docks it
again**, where it was.

1. **The window is the program's, not the dock's.** whisker opens no
   window and knows no host (D5, and §5af put windows in the host
   contract). The dock says a pane is floating; the program opens a
   window for it, and closes it when the pane is no longer floating. So
   the program's loop keeps the two in step after anything that may have
   changed the layout — one comparison per pane.
2. **A pane floats as its own pane tree** — the caption row and its
   content, the same trees it had docked — in **a second root the program
   owns**, which `wsk_dock_window(d, name, &froot, w, h)` makes: the
   window's size, its one item that pane, and the main root's `nest`,
   `str`, `buf` and `state` shared, so a memo in it edits the same buffer
   and a list keeps its selection. Its own `held`, `focus` and overlay,
   because those are a window's (§5af named one focus per window as not
   done; this gives the floating window its own). A tree may be in only
   one of the two places at once, and is: a floating pane is left out of
   its area, as a closed one is. `wsk_check` holds it — a pane in both
   would be refused as shared.
3. **`shown` gains a third value**, `WSK_DOCK_FLOAT` (2): 0 closed, 1
   docked, 2 floating. Its area and order are kept while it floats, so
   docking it again puts it back where it was. The saved line carries it
   in the same place (`files:L0:2:0;`) — **a layout saved before this
   loads as it did**, and every line step 1 wrote is still a layout.
   `wsk_dock_float(d, name, on)` is the program's way to do it without a
   person; `wsk_dock_shown` answers 2.
4. **`wsk_dock_feed` hears the floating window's toolkit too** — the
   program passes it that window's `ui` and notes: the double-click there
   docks, the × there closes (the pane, so its window goes). A grab there
   is ignored: dragging a floating window across the desktop is the
   platform's (its title bar), and dropping one onto the frame needs a
   drag across two windows, which no host reports.
5. **The demo**: a floating pane's window is the size it had docked (a
   side's width by half the window, an edge's height by the window's
   width); the window's own close button docks it back — a person who
   closes it has lost nothing; the caption's × closes it as it does
   docked. Ctrl-1/2/3 still show and hide; Ctrl-S keeps a layout with a
   pane floating and Ctrl-L opens its window again.

**Not done, named**: dropping a caption dragged out past the window's
edge (the SDL host reports the pointer there only while it captures it,
the browser not at all); where a floating window opens (the host
contract places no window); a floating pane's window size in the saved
line.

Done when: a double-click on a caption floats its pane — the frame
without it, its slot freed, and the second root checking and drawing the
caption and content at the window's size; the same in reverse; the
control that a single click on a caption does nothing and a double-click
on its × does not float; a memo in a floating pane edits the main root's
buffer; the × in the floating window closes the pane; a layout with a
pane floating saved, loaded, and a step-1 line still loading; the
floating window's picture through RV-9's rasteriser; in both hosts the
demo floats, docks and closes a pane — in Chrome by a double-click.

**What step 2 came to** (2026-11-16): as written, and **not a byte of
`whisker.h`** — the double-click is read from what the toolkit already
keeps (`ui->gin`, the grab tree a press is in; `hit_in`, `hit`, so the ×
is told apart), and a second root sharing the first's arrays is D5
again. One thing the code found: **a double-click's press would go on
to drag a tree that had just left the window**, so floating or docking
lets go of the grab it was pressed in.

**25 checks** (1,112 → 1,137): a single click on a caption and a
double-click's press on its × floating nothing (the controls); a
double-click floating Files — its edge kept, the frame closing up and
checking, its window's root checking and drawing the caption, × and
content at 300 × 200 and nothing of the frame; **the pane put back in
its area while its window still holds it, refused as a tree in two
places** (the control on the sharing); a grab in the window GRAB from
the toolkit and nothing from the dock; a double-click there docking it
where it was; a memo floated and typed into, the program's buffer
holding the text; a line with a pane floating saved, loaded, and a
step-1 line still docking; the × in the window closing the pane. The
picture (`dockfloat.ppm`, RV-9's rasteriser): Outline's window at the
C5's size, under 4 KB, its caption's trough across the top and **none
of the frame's dividers or captions under it** — 10,544 such pixels in
the frame, 0 in the window. Every earlier output — 45 files of the main
suite, `dock.ppm` among them — byte-identical.

The demo opens each floating pane's window at the size it had docked
(at least 240 × 150), keeps the keys with the frame's editor, and docks
a pane whose window is closed by its own button. In Chrome (`dock.mjs`,
15; web 153): one click on Outline's caption and no window (the
control); a double-click and a second panel, its caption drawn in it; a
double-click there and the panel gone, the title back on the left;
Output floated and its panel's close button docking it. Looked at: the
panel over the editor, the left area gone and the editor wider.

**Seen and left**: a floating window shows its title twice — the
host's bar and the pane's own caption, which is what is double-clicked
to dock it and holds its ×. Dragging a floating pane back onto an edge
of the frame waits on a drag between windows, which no host reports.

**Used by Matthew, 2026-11-16**: floating and docking again work in the
SDL window and in the browser.

## A third independent read, 2026-11-16 — grabbing to floating

Matthew agreed to it before tabs. The same two-reader shape, from
`c736105` (the second read): one on `whisker.h`'s grabbing and
`whisker_dock.h`, one on several windows in both hosts and the programs
that use them. **Eight in the headers (seven confirmed by running), six
in the hosts (three confirmed) and four lesser** — each with a check that
fails before its fix where one could be had. **1,152 checks** (1,137);
Linux host 62 (59); web 156 (153). Every earlier output — 45 files —
byte-identical.

**whisker.h and the dock**:

- **A grab that ended with no drop left the dock mid-drag** — a context
  menu or a dialog over it, a lifting lost: the drop bar stayed on the
  screen, and the next grab of *any* tree, the program's own, moved the
  pane where it was dropped. The toolkit now lets go of a grab on a
  context menu as it did under a dialog; the dock lets go of its drag
  whenever the toolkit has, follows only its own caption's DRAG and DROP,
  and begins afresh on every GRAB.
- **A finger held on a caption and dragged showed a tooltip mid-drag**:
  the grab went past the hold's slop check. A grab now ends the hold,
  and a selection, a divider or a scroll the press began.
- **A triple-click floated a second pane** — the one moved up under the
  pointer by the first's leaving. Exactly a double-click now.
- **Focus stayed in a pane that floated or closed**, so typing in the
  frame went into a field no longer in it. The dock drops the toolkit's
  focus when its field has gone with a pane.
- **The layout line**: a name with `:` or `;` saved a line that would not
  load (names with those, a space, or longer than the line keeps are
  refused); a line bad in its second record changed the sizes and the
  first record (load reads it all first now, all or nothing — and read
  past the end of a line that stopped inside a name); a line that fitted
  its buffer exactly was refused as too long.

**The hosts and programs**:

- **SDL made an event for a closed window window 0's** — its close a
  quit: the dock demo ended, the code editor closed the editor. Events
  still queued for a closed window are dropped.
- **A page that missed a window's closing kept its panel**, and the next
  window given the same number was drawn into it under the old title.
  A stream (re)opened drops the page's panels before it is sent the
  open ones; a panel opened again replaces one of the same number.
- **Window numbers were reused at once** (the browser), so events and
  documents on their way for a window closed reached its successor; the
  next number is now the next free after the last given.
- **A floating pane's window took the keys**, and the demo sent them to a
  pane with no field: lost. With no field focused there, they go to the
  frame.
- **Every SDL window leaked its driver state** (ASan: 96 bytes each);
  **a `wh_window` that failed** switched the program to WH_CLOSE and
  leaked what it had made; `wh_on` to a closed window drew into another
  (now nowhere, both hosts); SDL was not shut down when every window had
  closed; the code editor's pad left Output unpainted after it spoke.

**Named, not done**: Escape does not cancel a drag; the scratch pad has
no copy and paste; a programmatic `wsk_dock_float` or `wsk_dock_show`
leaves focus to the program (the demo moves it).

## 5af. Several windows (2026-11-16), written before its code

Matthew chose it after the second review. gBASIC's Qt backend measured
that a second window was never its gap (gBASIC `qt_gui_design.md` §0.17):
two windows open at once already worked. What it needed — and what a
whisker backend would have to answer — is the **lifecycle**: `qt.open` and
`qt.close` a window at a time; `on win.closed`, run while the window is
still readable; and `qt.run()` ending when the last window closes.

**whisker itself needs nothing** — the same finding as seats (§5ab). A
window is a root tree and a `wsk_ui_t`, which a program may hold as many
of as it likes (D5). What is missing is **in the host contract**, which
today opens one window, ever, and calls its close button QUIT.

1. **`int wh_window(w, h, title)`** opens another window and answers its
   number (1, 2, …; `wh_open`'s window is 0); **`wh_window_close(win)`**
   closes one; **`wh_on(win)`** says which window the documents after it go
   to, as `wh_to` says which seat. Each event carries **`win`**.
2. **`WH_CLOSE`**, with `win`: the person asked to close a window — its
   close button, Alt-F4. **The program decides**: it may read what is in
   it, close it (`wh_window_close`), or keep it. QUIT stays what it was
   for a program that opened one window and never asked for more, so
   nothing written against today's contract changes.
3. **SDL**: each window a real one — its own `SDL_Window` and its own
   `/w0` (RV-9's `drv_svgwin`, a device each), events told apart by SDL's
   window id. **The browser**: each window a floating panel in the page —
   a title bar to drag it by and a close button, the page's own HTML (the
   host's, not whisker's: whisker's rules are for what whisker draws), a
   canvas each; one in front, raised by a press. Separate browser windows
   were the other answer and are refused here: browsers block them as
   pop-ups, and a phone has none.
4. **With seats**: windows are the program's, and every seat sees all of
   them — a window opened is opened on every screen. (A window for one
   person only is a later question.)
5. **A demo**: the code editor's Ctrl-N opens a second editor window on a
   new buffer; closing the first while the second is open leaves the
   program running; closing the last ends it.

Done when: two windows in both hosts, drawn and typed into separately,
events told apart; WH_CLOSE heard and obeyed or not, as the program says;
the last one closed ends the program; a one-window program exactly as
before (the existing host suites, unchanged, are the control); in
Chrome, two panels, the second dragged by its title bar, raised by a
press, closed by its button.

**What it came to**: as written, and **not a byte of `whisker.h`
changed** — as with seats, D5 carried it. The main suite is unchanged at
1,069; every earlier output — 44 files — byte-identical. The Linux host
58 (52); the web 138 (133). Every existing host check passes unchanged:
the control that a one-window program is the host it was.

- **SDL** (6 checks in the self test): before any second window, a close
  button is not WH_CLOSE (the control); a second window is window 1, an
  SDL window of its own; a key in it arrives from window 1; a document
  drawn to it fills its every pixel and none of window 0's; its close
  button is WH_CLOSE from window 1; closed, it is gone and window 0 stays.
  RV-9's driver draws through panel functions that know no window, so
  the host keeps a *current* window — `wh_on` — and each window its own
  `/w0`, a device each.
- **The browser** (5 checks, in Chrome): Ctrl-N in the code editor opens
  the scratch pad as a panel; typing goes to it (330 pixels changed);
  dragged by its title bar it moves exactly 100,50; a click on the editor
  gives the editor the keys back; its close button closes the pad and the
  editor goes on. Looked at: the pad floating over the editor, typed into.
- *Found in the building*: the page sent each panel's events marked with
  its window and the host never put the number on the event, so the pad's
  typing went into the editor — which the check on typing caught at once.

**Used by Matthew, 2026-11-16**: Ctrl-N in the SDL window -- the scratch
pad works.

**Named, not done**: each window keeps its own focus, so the editor's
caret shows while the pad has the keys; a window for one seat only; a
late page is sent the windows and the program asked to draw each, but a
window's documents are not kept for it; a window's size is fixed.

## 5ae. Choosing a file (2026-11-16), written before its code

Matthew chose it as the next desktop gap. gBASIC asks it three ways —
`choose_file` (which existing file), `choose_save` (what shall I call it),
`choose_folder` (which folder) — with a title, a starting folder, a name
and a filter, and a cancel that answers *nothing*, never `""` (gBASIC
`docs/qt_gui_design.md` §0.16). Qt's chooser is a widget the desktop
draws; whisker has none, and **cannot read a folder** — no libc, by rule.
So the work splits three ways, and only the first is the toolkit's:

1. **A modal dialog** — `wsk_ui_dialog(ui, sub, w, h, &y0, &y1)`: tree `sub`
   opened over the window as §5l's overlay is, but **w x h, centred**, and
   **modal**: a press, a right-click, the wheel off it do nothing at all
   (a menu's press off it closes it; a dialog's must not, or a stray tap
   loses what was typed); hovering off it rests on nothing; the arrows are
   its fields' and lists', not a menu's. **The keys are the dialog's**:
   Tab walks its fields, buttons and lists, typing reaches its fields, as
   they do the window's. It closes by Escape (CLOSE, as a menu's) or by
   **`wsk_ui_dialog_close`**, and either way **focus goes back** to what had
   it before the dialog opened. `WSK_NO_OVER` has none of it.
2. **The chooser — `src/whisker_chooser.h`**, a second header, under the
   same rules (no libc, no `.bss`, no pointer tables): it builds a chooser
   in the **caller's memory** — a title, the folder, Up, a list of the
   folder's entries (folders first, each sorted, those the filter does not
   admit left out), a name field (not for a folder), Cancel and Open/Save/
   Choose — into tree slots and string slots of the root the program sets
   aside for it, and **reads folders through a function the program
   gives** (`wsk_lister_t`): whisker never touches a filesystem, so a
   desktop's is POSIX, a browser host's is the server's, and an RV-9
   module's would be RV-9's. A click on a file puts its name in the field;
   a click on the chosen folder, or Open with a folder chosen, goes into
   it; Up goes out; Open/Save/Choose answers the path; Cancel or Escape
   answers **cancelled**, never an empty path. `wsk_chooser_answer` drives
   it as gBASIC's `qt.answer` does — a path, or a cancel — for tests.
3. **The hosts**: a POSIX lister (`host/linux/lister.c`), and the code
   editor (`code.c`) opens a file by Ctrl-O and saves one by Ctrl-Shift-S,
   in the SDL window and the browser alike.

Done when: (1) modal by the numbers — a press off it nothing, Escape
CLOSE, Tab within it and round, typing into its field, focus restored on
closing, the control that a menu still closes on a press off it; (2) the
chooser over a lister that is not a filesystem — sorted, filtered,
folders first, into a folder and out, a file chosen, a name typed and
saved, a folder chosen, a cancel answered as cancelled; a picture; (3) in
Chrome, Ctrl-O in the code editor, a file chosen, and its text in the
editor.

**What it came to**: as written, in three parts. **1,053 checks** (1,018);
every earlier output — 43 files — byte-identical; web 126 (122).

1. **The dialog** (11 checks): opened 200 x 120, centred, modal, the
   window's field giving up focus; a press and release off it nothing; a
   right-click and the pointer resting off it, nothing; Tab to its field,
   and round its three stops, never out; typing reaches its field and not
   the window's; a press on its OK clicks **and does not close it**; Escape
   CLOSE with focus back on the window's field; closed by the program,
   the same; and the control, a menu, still closed by a press off it.
   *Found in the building*: an overlay's button clicks and then closes it —
   right for a menu, wrong for a dialog, where OK may refuse what was typed
   and Up must stay. A dialog's buttons only click now.
2. **The chooser** (21 checks, over a folder tree that is no filesystem):
   too few slots refused; an unreadable folder refused with no dialog;
   Open in /home/me with `*.bas` — folders first, then files, each sorted
   without case, `notes.txt` filtered, `.profile` hidden, a name the
   window cannot draw left out; drawn; a click on a file names it, again
   chooses it, and the dialog closes; a folder clicked twice is entered;
   Up, Up at the top; Cancel and Escape cancelled, never an empty path;
   Save as with a name offered and typed onto, Enter; a folder chosen,
   with none chosen and with one; `wsk_chooser_answer` with a path and
   with none. Compiled under RV-9's module flags it needs nothing but the
   program's lister — no libc, no `.data`, no `.bss` — though its own
   size (~30 KB at 256 entries) is a desktop's, not a module's stack's.
   A picture through `raster.c` (`chooser.ppm`, looked at).
3. **The code editor**: Ctrl-O and Ctrl-Shift-S, through a POSIX lister
   (`host/linux/lister.h`). In Chrome: Save as, a path typed over the name
   offered, Enter — the file written with what had been typed; Ctrl-O, a
   path typed, Enter — that file in the editor; Ctrl-O then Escape, nothing
   opened (the control). A file the window cannot draw is refused and the
   open one kept.

**§7's question**: overlays cost a toolkit program 264 bytes more (the
dialog); `WSK_PANEL` 4. The chooser is a second header, paid only by a
program that includes it.

**Afterwards, Matthew**: *"seems functional until I push the down arrow
past the bottom."* The chosen row was **never drawn** — a selecting stack
painted its choice for a button or a label, and the chooser's rows are
text items (so a long name is not cut at a label's 31 characters). The
arrows moved an invisible choice, and past the list's bottom the list
scrolled to keep in sight something nobody could see. A chosen text item
is drawn as a label's is now; a check on the chooser asserts its row in
the selection's fill (and fails on the header without the fix), and in
Chrome, Down twelve times past the bottom leaves the chosen row drawn and
in view. 1,054 checks; web 127; 44 earlier outputs byte-identical.

**And then, the editor itself** (Matthew, in the SDL window: the arrows
move the caret *"until I move past the bottom of the source code then
locks up"*, and a drag's selection *"follows the mouse cursor a bit
slowly"*). Not a lock: **every frame was over 4 KB and dropped**. The
editor drew whatever rows changed as one document, and scrolled into
`sample.bas`'s busier lines — more colour runs — its documents passed
4,096 bytes (5,718 by the 40th line, measured over the browser host,
which has no limit and so had never shown it), and RV-9's window, which
the SDL host compiles, dropped each one. The floor met the same wall
zoomed out (§5q step 2b) and fixed it in its own program; the answer is
the host's now, `host/linux/fit.h`: one document if it fits, else halves
on 8-row bands. And the editor draws when its events have run out rather
than for each: a drag sends a move for every pixel, and drawing each had
left the window behind the pointer. `host/web/docsize.py` walks the caret
80 lines down: 114 documents, the largest 4,082 bytes — and run against
the editor before the fix, it fails.

**Used by Matthew, 2026-11-16**, in the SDL window: Ctrl-O, Cancel; then
a file chosen and opened.

**Named, not done**: no keyboard path into a row from the name field but
Tab; the list has no type-to-find; a chooser's strings are one-line
(a long path is cut at the window's edge); gBASIC's `qt.dialog()` oracle
has no whisker twin yet — the chooser's own fields are the oracle.

## 5ad. Pinch — two fingers zoom a world (2026-11-16), written before its code

Matthew chose it after the review. A phone now gets a floor its own size
(§5ab step 2) and the P4 is a five-point panel, but a finger can only pan
a world: zoom is the wheel's and the keyboard's. Pinching is what every
touch screen teaches.

1. **Which finger**: `wsk_event_t` gains **`finger`**, the platform's number
   for it — RV-9's `/touch` `id`, a browser's `pointerId`, SDL's `fingerId`
   — on DOWN, MOVE and UP. A mouse, and every program that never sets it,
   is finger 0, which is today exactly. whisker tracks which finger went
   down first; that one presses, clicks and drags as always.
2. **A second finger** going down while the first is still down, both on
   the same world, starts a **pinch**: the first finger's press is let go
   — no click on lifting, a held button released, a hold for a tip ended,
   a drag that had begun stopped — and whisker keeps the fingers' distance,
   the zoom, and the world point under their midpoint.
3. **Either finger moving**: the zoom is the starting zoom times the
   distance now over the distance then, clamped as the wheel's is, and the
   view is placed so **the world point that was under the midpoint is under
   the midpoint now** — so a pinch also pans, as on a phone. `WSK_NOTE_VIEW`
   with the world's rows. Integer arithmetic: a square root of a 32-bit sum
   of squares by bits, no `sqrt`, no 64-bit division.
4. **Either finger lifting** ends the pinch; the other is inert until it
   lifts too — no click, no drag, no pan.
5. A second finger anywhere but on that world — and any third finger — is
   ignored, as today. A pinch on a scrolling list is not this step.
6. A **trackpad pinch** reaches a browser as a wheel event with Ctrl held,
   and a world already zooms on the wheel: nothing to add.
7. The hosts: the browser sends each pointer's id on `D`, `M` and `U`; SDL
   each finger's; wnest (and any module) RV-9's `id`.
8. Under `WSK_NO_WORLD` there is nothing to pinch, and the code is compiled
   out with it.

Done when: two fingers apart double the zoom about their midpoint, by the
numbers; together, half; moving together they pan; clamped at the world's
limits; the first finger's press neither clicks nor drags after the second
lands; lifting one leaves the other inert; a second finger off the world,
or a third, changes nothing (the controls); one finger alone is exactly as
before; and in Chrome, two touch points spread apart zoom the floor.

**What it came to**: as written. **1,013 checks** (1,003): 10 in the
suite; every single-finger check before it unchanged, which is the control
that one finger is what it was. Every earlier output — 43 files — byte-
identical. Web 117 (116).

- In the suite: a first finger on B holds it; a second 100 px away lets B
  go, its rows repainted; spread to 200 apart, zoom 2 with the world point
  that was under the midpoint (160,85) under the new one — the view at
  55,43 — and in to 150 apart, 1.5 likewise; a third finger, down and
  moving, nothing (the control); pinched to 5 px, the bounded world's
  floor of 82; one lifted, the other neither pans nor clicks; then one
  finger alone clicks (the control); a second finger on a bar above the
  world, no pinch, and the first's tap still clicks; and a pinch whose last
  lifting was lost is ended by the next press, which clicks.
- In Chrome, two touch points 100 px apart spread to 200: the floor's zoom
  284 → 568, exactly twice.

**Found on the way**: a browser follows a tap with a mouse press and
release of its own, for pages that know only the mouse. Harmless while
every pointer was one — a press twice is a press — but with fingers told
apart that mouse press was a second finger: a pinch whose last lifting
never came, after which nothing on the floor answered. The page now drops
mouse events within 800 ms of a touch's last; and whisker ends a pinch
still waiting for a lifting when a new press comes, so a lost one cannot
hold a window for ever.

**§7's question**: 704 bytes to a toolkit program (wnest 31,764 → 32,468
at the default); nothing to `WSK_PANEL`, which has no worlds.

**On a phone, 2026-11-16**: Matthew opened the floor on his phone over the
LAN and pinched it — it works.

## 5ac. Tooltips — on a mouse, a finger and a key (2026-11-15), written before its code

Matthew: *"With a mouse hover, this is obvious but what about for touch
displays? Maybe two finger touch?"* — and, on the answer, *"build it that
way"*. Two fingers was set aside: nobody finds it, and it is pinch's and
two-finger scroll's. **Press and hold** is what a phone already teaches —
Android shows a toolbar icon's tooltip on a long press, and lifting then
does nothing.

1. **What starts a rest**, each restarting the count:
   - a mouse **resting** on a widget (§5aa's hover, its target changing);
   - a **finger held** on one — a press whose `key` carries the new
     **`WSK_MOD_TOUCH`**, which a host sets on a press from a touch screen
     (SDL's fingers, the browser's touch pointers, the P4);
   - **keyboard focus** arriving on one by Tab.
2. **Time**: whisker has no clock (it never had). **`WSK_EV_TICK`**, `d` the
   milliseconds since the last tick, is how time reaches it; a host
   contract gains **`wh_ms()`** so a loop can measure them. A program that
   never ticks never gets a tip.
3. After **500 ms** of rest (`ui.tip_wait`, the caller's) whisker says
   **`WSK_NOTE_TIP`** once, with the widget. **The text is the program's**:
   it answers with **`wsk_ui_tip(ui, text, &y0, &y1)`** — or does not, and
   there is no tip. Widgets may be in flash and some tips are worked out
   when asked ("Ana, 12 m away"), so the text is never a widget field.
4. **whisker draws it**: one line in a box of the window's ink with its
   background's colour for the letters — inverted, so it reads over
   anything — placed below the widget, else above, kept on the screen
   across, cut to fit. On the root, after any overlay; drawn, never hit:
   it takes no press from what it covers.
5. **Closing**: the pointer resting on something else, a press, a key,
   typing, the wheel, a context menu — and for a finger, lifting or a drag
   past the slop. **A finger lifted after its tip showed does not click**:
   the hold was used. Lifted before — or when the program gave no tip —
   it clicks as always. A mouse press never shows a tip, held or not.
6. **The context menu**, which a long press also asks for on a phone: the
   program decides per widget — one with a menu ignores TIP and opens its
   menu on MENU; one with a tip answers TIP. Nothing in whisker chooses.
7. **`WSK_NO_TIP`**, implied by `WSK_NO_INPUT`. Not set by `WSK_PANEL`: a
   touch panel holds a finger as well as a desk rests a mouse.

Done when: a rest of 499 ms says nothing and 500 says TIP, once; a tip
shown below, above at the bottom, clamped at the right, cut at the width;
closed by each closer with its rows; a finger's tip eating the click and a
declined one not; a mouse press held never tipping; a drag cancelling; Tab
tipping; text refused as a label's is; nothing drawn without a tip (every
earlier output byte-identical); a picture; and in Chrome a poster tipped by
a mouse resting and by a finger held.

### What it came to, 2026-11-15

As written. **995 checks** (972): 22 in the suite, the picture, a 26th
switch built. Every earlier output — 42 files — byte-identical. Web 106
(101), the Linux host 51.

- In the suite: 499 ms of rest says nothing and 500 says TIP, once; asked
  but unanswered draws nothing (the control); answered, a box below Save at
  42..66, 120 wide, drawn last in the window's ink with its letters in the
  background's; the mouse moving on closes it with its rows; a tip nobody
  asked for refused; at the bottom it goes above; wider than the screen it
  is the screen's width, its text cut to 39 characters; text the window
  cannot draw refused. A mouse pressed and held 800 ms never tips and
  clicks; a finger held 500 ms tips, and lifted then does not click — but
  held as long with no tip given, it does (the control); a finger moved
  40 px is dragging, no tip; a long press that asked for a menu does not
  also click; Tab to a button, 500 ms, TIP; typing closes it.
- **At the pixels** (`tooltip.ppm`, looked at): the box under Save, over
  the label, 2,302 pixels of the ink and 578 of letters.
- **In Chrome**: the mouse resting on a poster's title shows its tip — a
  white box of ~7,000 pixels under it — and moving off closes it (167 left:
  the abstract's own letters); a finger (`Input.dispatchTouchEvent`) held on
  Visit shows *Visit "Tiny GUIs on RISC-V"* and lifting does not visit; a
  quick tap visits exactly once (the control — the browser's mouse events
  that follow a touch do not press twice).
- The floor's tips are worked out when asked: a poster's abstract, Visit's
  title, a person's name and distance ("Ana, 12 m away"), your own "(you)".

**Found on the way**:

- **A long press that asked for a menu also clicked** when the finger
  lifted — true before tips, and visible with them. A context menu asked
  for during a press now ends that press's click.
- **A test run cut short left Chrome running**, with its pages pointed at
  the next run's program on the same port — they rejoined as extra seats,
  and the seat checks failed for a reason that was not the code. Every
  browser test now kills its Chrome and program however it ends.

**§7's question**: 912 bytes to a toolkit program; kept by `WSK_PANEL` —
168 bytes on a small panel, 808 on the keyboard module, which uses the
toolkit. **Not checked by hand**: SDL's `WH_MOD_TOUCH` on a real
touchscreen (the test harness cannot fake one). **On the P4, 2026-11-16**
(wnest, RV-9 `c068b04`, ticks through `wsk_ui_tick` from `env->time_ms`):
Matthew held a finger and the tip showed; a quick tap still clicked.

## 5ab. Seats — several people at one program (2026-11-15), written before its code

Matthew chose it from five: the step toward the conference he means to
make, which is many people on one floor. §9.6 named the shape — the
application where its data is, a screen wherever a person is — and the
browser host (§5k) is already half of it: but **every page it serves is
the same screen**. Each document goes to every page and every page's
events go into one queue, so two browsers are one person with two
monitors. What is missing is a *seat*: one person's screen and input.

**whisker itself needs nothing**, and that is D5's payoff rather than an
accident: whisker keeps no state, so a program with several seats keeps
several — a root tree and its nest copies, a `wsk_ui_t`, a view — each
pointing at the **same** widgets and the same `place` arrays where they
are shared. What has to change is the host contract and the program.

1. **The contract** (`host.h`): `wh_event_t` gains **`seat`**, which screen
   an event came from. **`wh_seats(1)`** says the program serves seats;
   from then on the host sends **`WH_JOIN`** when a screen arrives (for
   each one already there, at once) and **`WH_GONE`** when it goes, and
   **`wh_to(seat)`** sends the documents after it to that screen alone
   (-1, every screen). Seats are small numbers below **`WH_SEATS`** (16),
   reused after GONE, so a program can index arrays by them. A program that
   never calls `wh_seats` sees exactly today's host: every page mirrors
   one screen, and a late page is sent the picture so far.
2. **SDL**: one seat, 0 — `wh_seats(1)` sends one JOIN, `wh_to` does
   nothing. A seated program runs unchanged in the desktop window.
3. **The browser**: a page's seat is its `/events` connection. The host
   tells the page its number first (`S n`), and the page posts its events
   to `/ev?s=n`; an event from a seat that is not connected is dropped.
   The page reconnecting (a reload, a network blip) is a GONE and a new
   JOIN. The clipboard goes to the seat that copied.
4. **The floor** serves seats: a screen that joins **takes over a person**
   walking the floor — the first one free — and that person stops
   wandering; leaving gives them back. Each seat has its own view, its own
   following, its own status line and hover, and **its own speech scaled
   and faded by distance from its own person**, so each seat keeps its own
   copy of `place` (the people's and posters' positions copied in from
   the program's model every frame). The drawing order is shared, as a
   moved poster is: one floor. Person 0 is renamed Max — every seat's
   person is "you" to that seat alone.

Not in this step, and named: seats of different sizes (every seat is the
program's one device size, and the page scales it); any authentication
(a page may post as any connected seat — a LAN demo, not a service); a
repaint narrower than a seat's whole view when someone else moves.

Done when: a seatless program mirrors as before (the existing web checks,
unchanged, are the control); in Chrome two pages are two people — each
told who it is, a click in one walks its own person and not the other's,
the second page sees the first's person move, each has its own view and
its own hover; a page closed gives its person back; and the SDL window
runs the seated floor as seat 0.

### What it came to, 2026-11-15

As written, and **not a byte of `whisker.h` changed** — D5 carried it. The
web host's 87 checks pass unchanged (the control: a seatless program is
the host it was), plus **9 in a new `seats.mjs`**, two Chrome pages on one
floor:

- each joins as its own seat — the first walks Max, the second Ana;
- Right on each pans that page's view alone: both say `view 227,0`, where
  one shared view would have gone to 354;
- a click on the first walks Max, not Ana; **the second page sees Max
  walk**, from x 277 to 565 on its own canvas — exactly where its view puts
  him — and its own status line says "You are Ana.", with Max's words small
  and faded because Ana is far from him (looked at);
- the second points at Max and its hover names him; a click there walks
  Ana and leaves Max's walk alone;
- the page closed, Ana walks on by herself; a new page is Ana again.

Two things the run taught:

- **A page navigated away did not leave.** Chrome kept the event stream's
  connection open after `about:blank`, so the host never saw it close and
  the page's return was a third seat. Closing the tab closes it; a reload
  does too. A seat that goes quietly is the host's to time out — named,
  not done.
- **Max wandered off before anyone came**, so where he stood depended on
  how fast Chrome connected. He now waits at the door until the first
  screen takes him — which is also the right thing for a real hall.

Person 0 is Max now ("You" was every seat's name for itself); the floor's
existing checks say Max. In the SDL window the floor is one seat, 0, and
draws as before (2,076 bytes a frame).

**Named, not done**: seats of different sizes; authentication; a seat's
quiet departure (a timeout or a heartbeat); every seat redrawn whole on a
frame where anyone moved — at 16 seats, 16 documents a frame.

### Step 2, written before its code (2026-11-15): a seat that goes quietly, and a seat its own size

Matthew: *"very nice... ok.. next"*. Two of step 1's named gaps are what a
real hall would hit first: a phone locked or a tab navigated away keeps
its person for ever, and a phone is handed the program's 1024 x 600
shrunk to a postage stamp.

1. **Going quietly.** The page says it is still there — `Y` every two
   seconds — and the host drops a seat it has not heard from in six
   (`WH_GONE`, as a closed connection is). A page also says `G` as it is
   hidden for good (`pagehide`, sent as a beacon, which a leaving page may
   still send), so a navigation leaves at once rather than six seconds
   later. Only while serving seats: a mirrored page needs neither.
2. **Each seat its size.** The page says its size in CSS pixels — `Z w h`
   — once it knows its seat and whenever it is resized; the host keeps it
   per seat, bounds that seat's points by it, sizes its documents' canvas
   by it, and tells the program **`WH_SIZE`** (`x`, `y` = width, height).
   CSS pixels, so a phone's text is the size its own text is. A program
   that ignores WH_SIZE draws at its one size, and the page scales it, as
   now.
3. **whisker: `wsk_world_view(root, world, vx, vy, zoom, &y0, &y1)`** —
   set a world's view as a drag or the wheel would: the zoom clamped (no
   further out than a bounded world whole), the view kept inside a bounded
   world, wrapped on a torus. A program resizing a window whose world is
   bounded needs it: a seat twice as wide as before may see past the edge
   of the floor at the old zoom, which `wsk_check` refuses (`WSK_E_SCROLL`)
   — so the program asks for the view it had and gets the nearest one
   allowed. 1 if it changed, with its rows; `WSK_E_NOTFOUND` for no world.
4. **The floor**: on WH_SIZE, that seat's window becomes that size —
   root and area — its view re-set through `wsk_world_view`, drawn whole.

Done when: `wsk_world_view` clamps a zoom too far out, keeps a bounded
view in, wraps a torus, and leaves a good view alone (the control); in
Chrome a page of 400 x 700 gets a 400 x 700 floor while the other stays
1024 x 600; a page navigated away is gone at once; a page frozen (no
script runs, as a locked phone) is gone within six seconds, and one that
is not frozen is not (the control).

**What it came to**: as written. **972 checks** (963): 9 in the suite for
`wsk_world_view` — set as asked and its rows; the same again 0 (the
control); kept inside at 680,0; a zoom of 64 clamped to 82, the whole
world; a torus wrapping 450 to 50 and -20 to 280; **a window grown to 1100
wide, refused, then the view it had asked for again: zoom 282, accepted**;
by id in a window, only its rows; not a world, NOTFOUND. Every earlier
output — 42 files — byte-identical; the world's bytes in a module
unchanged (the function is only compiled where it is called).

In Chrome, `seats.mjs` (14 now): the second page made 400 x 700 is told so
— `size seat 1 is 400x700` — and its canvas is 400 x 700 while the first's
stays 1024 x 600 (the control; looked at: a phone's floor following Ana);
navigated away it is gone within a second, by its beacon; frozen in the
debugger, as a locked phone's page is, it is gone after six seconds of
silence, while the first page, heard from all along, stays (the control).

Found on the way: **the browser's hover at -1,-1 — the pointer leaving
the page — had always been dropped by the host as a point off the
screen**, since §5aa; it reaches the program now. And the first draft
read the canvas size 14 characters past `viewBox="0 0 `, which is 13 —
1024 became 24; the size is measured from the literal now.

`floor.mjs` sets its page to 1024 x 600 before it loads: a seated floor
takes the page's own size, and every position it checks was worked out
for that one.

## 5aa. Hover (2026-11-15), written before its code

Matthew chose it after moving items. A desktop needs to know what the
pointer is resting on — for a tooltip, a status line, a poster's abstract
on the conference floor — and whisker has never been told: both hosts
report motion **only while a button is held**, because a finger only
moves while it is down (D7: the mouse stands in for touch).

1. **The host says so**: `WH_HOVER`, the pointer moved with no button held,
   at x, y — or left the window, at -1, -1. A host that cannot hover (a
   touch panel, the P4) never sends it; the contract needs nothing else.
   SDL: motion with no button, and the window's LEAVE. The browser: a
   *mouse or pen* `pointermove` with no buttons, and `pointerleave`.
2. **`WSK_EV_HOVER`** into `wsk_feed`. The toolkit keeps what is under the
   pointer — the deepest widget, as a press would find it, and its tree —
   in the caller's `wsk_ui_t`, and says **`WSK_NOTE_HOVER`** (the tree, the
   item, the word on a paragraph) **only when that changes**; `in` 0 and
   item -1 when it comes to rest on nothing. A hover over a pressed button
   or during a drag is not sent by a host, and is ignored if it is.
3. **Nothing is drawn.** Hover costs no repaint and no byte of any
   document: what it means — a tooltip after a dwell, a lit button, a
   status line — is the program's, which owns the clock (whisker has none).
   A hover highlight drawn by whisker is a later question with a price: a
   repaint of two widgets' rows on every crossing, which on the P4 is a
   finger the panel does not have.
4. **`WSK_NO_HOVER`**, set by `WSK_PANEL` and implied by `WSK_NO_INPUT`.

Done when: a hover onto a button, along it (nothing said), off it onto
bare background (in 0), into a nested stack, onto a world's item and a
poster's button; a hover while pressed ignored; the hosts: SDL's motion
without a button is HOVER and with one is MOVE (the control), and the
browser's; the floor says what you point at — a poster's abstract, a
person's name — in Chrome.

### What it came to, 2026-11-15

As written. **963 checks** (950 before): 12 in the suite and a 25th
switch built; the Linux host 51 (+3), the web 85 (+3). Every earlier
output — 42 files — byte-identical.

- In the suite: onto a button (HOVER, nothing to repaint), along it
  (silence), onto bare background (in 0, item -1 — at first -3, hit's
  "not found", which the check caught and the toolkit now says as -1), on
  along nothing (silence), into a nested row's button (its own tree), out
  of the window (nothing); a hover while pressed ignored, and the same one
  after release heard (the control); in a world zoomed 2, a poster's
  button where it is drawn and the poster in its padding.
- **SDL**: motion with no button is `WH_HOVER` at the point; with the
  button, `WH_MOVE` (the control); the window's LEAVE is hover at -1,-1.
  The window says where the pointer rests as it opens, which shifted every
  later check by one event until the harness set hover aside — a program
  that does not want hover ignores it the same way.
- **Chrome**: resting on a poster prints its whole abstract — the floor's
  status line became a text item, since a label holds 31 characters —
  bare floor says nothing new (the control), a person gives their name.

**§7's question**: 48 bytes to a toolkit program; `WSK_PANEL` and below
have none (`WSK_NO_HOVER`).

**Named, not done**: hover is not re-asked when the world moves under a
still pointer (a pan, a walk, a MOVE) — the next motion says it; whisker
draws no hover highlight; a tooltip is the program's (an overlay, or a
status line as here).


---

## 5r. Iteration 17 — a host that has more says so (D21's runtime half)

**Written 2026-11-14, before any code**, Matthew having said go and gone out.
D21 put whisker's tiers in the build; this is the same principle at run
time. Everything whisker has drawn until now is what `/w0` can draw: ASCII,
one monospace face, no image, no clip, no opacity. Three iterations found the
cost of that being the only answer — Studio's `▾`/`▸` refused (§5p), a label
popping rather than sliding at a scroll's edge (D12), fade without opacity
(§5q) — and the browser host (§5k) can do all of it.

### The rule

**A host declares what it can draw beyond `/w0`; whisker uses no more than
that; and a tree that needs what its host lacks is refused, by name.** The
declaration is a set of bits on the root — `root.caps` — that a program fills
from its host (`wh_caps()` in the host contract; 0 on RV-9, whose modules
need not say anything). **With `caps` = 0 every document is byte for byte what
it was**, which is the first done criterion and the reason this is safe.

| bit | what the host can do | what whisker does with it |
|---|---|---|
| `WSK_CAP_UTF8` | draw text beyond ASCII | accepts UTF-8 in labels, buttons and text items; measures a character, not a byte |
| `WSK_CAP_IMAGE` | draw `<image>` | draws `WSK_IMAGE`, a picture from a URL; without the bit a tree with one is refused, **`WSK_E_HOST`** |
| `WSK_CAP_CLIP` | clip to a rectangle | a scrolling stack's content is clipped rather than cut: a label half out of view **slides** (D12's open question) |
| `WSK_CAP_OPACITY` | draw transparency | declared now; the world's fade will use it (§5q) |

### What is not changed, on purpose

- **Fields and memos stay ASCII.** Editing UTF-8 — a caret that steps over a
  character of several bytes, input that composes — is its own work, and a
  field that half-handles it is worse than one that refuses.
- **Monospace is still the measure.** A character is half its font size wide,
  whatever script it is in; a host with proportional fonts is the next step
  of this rule, not this one.
- **No substitution.** A host without `WSK_CAP_UTF8` is not sent `?` for `é`:
  the tree is refused (`WSK_E_TEXT`), as it always was.

### Done criteria

1. With `caps` = 0, every earlier output byte-identical.
2. UTF-8: accepted with the bit and refused without; widths counted in
   characters — `"▾ src"` is five wide, not seven; truncation never splits a
   character.
3. Images: drawn with the bit, refused by name without; an href that would
   break the document (`"`, `<`, `>`) refused.
4. Clipping: a scrolled pane with the bit draws a `<clipPath>` and its label
   half in view, and without the bit exactly what it did.
5. Hosts: SDL and RV-9 declare nothing; the browser host declares UTF-8,
   images and clipping, and in headless Chrome Studio's arrows draw, an image
   draws, and the canvas still equals a full redraw.
6. Profile and cost, by measurement.


### What it came to, 2026-11-14 (evening)

Built the same evening; criteria 1–6 met. **523 checks** in `src/run.sh
--module` (507 before): 18 in the suite; the every-switch build now covers
**15** profiles and switches. Every output of the commit before — 31 files —
byte-identical, which is criterion 1 and the point: a host that declares
nothing gets exactly what whisker always drew.

- **UTF-8**: refused without the bit, as ever, and never substituted;
  accepted with it; **measured in characters** (`▾ src` is 5 wide, not 7
  bytes); truncated to whole characters (three Greek letters are six bytes,
  never five); and malformed UTF-8 — a stray continuation byte, an overlong
  spelling, a character cut short — refused even by a host that draws UTF-8.
- **Images**: `WSK_IMAGE`, its URL by index in `str`; refused **by name,
  `WSK_E_HOST`**, for a host that has not said it can draw one; an href that
  would end its attribute refused. Drawn whole or not at all unless the host
  clips — a cut rectangle would squash a picture, not crop it.
- **Clipping**: a scrolling stack's widgets inside a `<g>` clipped to its
  area, drawn whole, so a half-visible label **slides** — D12's open question,
  answered for a host that can. The control: without the bit, the same pane
  is cut by arithmetic exactly as before. `hit` still cuts by arithmetic.
- **The hosts**: `wh_caps()` joins the contract. SDL — RV-9's rasteriser —
  says nothing; the browser says UTF-8, images and clipping, and serves
  `static/` (nothing above it). An SVG drawn as an image may load nothing
  from outside itself, so **the page fetches each image once and inlines
  it**. `edit.c` asks its host and uses what it has: Studio's own `▾`/`▸` in
  the tree and a logo in the browser, `+`/`-` and no logo under SDL — the
  same program, more where there is more (D21).

**§7's question**: the default is **12,576** for a small panel (11,472
before). `WSK_PANEL` leaves out images and UTF-8 — the P4's own screen draws
neither — and is **9,784**, the rest being the clip, which costs nothing until
a host claims it. `WSK_MINIMAL` **3,784**, eight bytes *less*.

**Not done**: opacity has its bit and no user until the world (§5q);
proportional fonts are the next step of the same rule; fields and memos stay
ASCII.

---

## 5s. Iteration 18 — a desktop's plumbing: right-click, selection, the clipboard, shortcuts

**Written 2026-11-14, before any code.** Matthew: *"The tree looks great. go
ahead next."* Next on the list agreed that morning was the host plumbing that
§6.1's bar 2 names under items 2 and 3. Of those, this iteration takes the
three that come up whenever a person sits at a desktop: **right-click**,
**the clipboard** (which needs **selection** in a field before it has
anything to copy), and **keyboard shortcuts**. File dialogs, a second
window, a draggable divider, undo and input methods are not in it.

### The rules

1. **A secondary press is its own event, not a button number.**
   `WSK_EV_MENU` at a point, which a host makes from a right-click (or, in a
   browser, from whatever the platform calls asking for a context menu —
   which on a phone is a long press). The toolkit answers with
   **`WSK_NOTE_MENU`**, naming the widget under the point as CLICK does
   (`in`, `item`, and `value` the word on a text item), or `item` = -1 over
   nothing. It does not open a menu: **which menu, if any, is the
   program's**, and it opens one where the pointer is with
   **`wsk_ui_open_at`** — `wsk_ui_open` with a point for an anchor (§5l's
   placing rule: below it, else above it, kept on screen). A MENU on a field
   that has not got focus focuses it, caret where the pointer is, so that the
   program's *Paste* goes there; on the focused field it leaves caret and
   selection alone, so *Copy* copies what was selected. A MENU off an open
   overlay closes it first (CLOSE, then MENU). A MENU while a press is held
   lets the press go, so the release that follows is not a click.
   The keyboard's way to the same thing is `WSK_KEY_MENU` (the Menu key,
   Shift-F10): MENU on the focused widget.
2. **Modifiers ride on the key.** `ev.key` gains three bits —
   `WSK_MOD_SHIFT` 0x100, `WSK_MOD_CTRL` 0x200, `WSK_MOD_ALT` 0x400 — and
   below them either a named key (1–13, as before) or **a printable
   character, lower-case**, for a chord: Ctrl-S is `'s' | WSK_MOD_CTRL`. A
   key without modifiers is exactly what it was, so every program and test
   so far is untouched. On a pointer press the same bits say whether Shift
   was held.
3. **A chord no widget used is the program's.** A key with Ctrl or Alt that
   the toolkit did not use comes out as **`WSK_NOTE_KEY`**, `value` the key.
   That is the whole of shortcuts: the program says what Ctrl-S means, and no
   table of them lives in whisker — §4.1 would forbid it anyway. Plain keys
   nobody used still say nothing, as before, so an arrow with no focus is
   not a notice.
4. **Selection is the caret and a span, in the caller's buffer.**
   `wsk_buf_t` gains `span`: the selection runs from the caret to caret +
   span, either way, **0 meaning none — so a buffer zeroed, or initialised
   as before, has no selection**. The anchor is the end the caret is not at.
   Shift with Left, Right, Home, End, Up and Down moves the caret and keeps
   the anchor; the same keys without Shift collapse the selection (Left to
   its start, Right to its end). Ctrl-A selects all. Typing, Backspace,
   Delete and Enter in a memo **replace** the selection. A press in a field
   puts the caret there and drags select from it; Shift-press extends from
   the anchor. `wsk_ui_init` clears every buffer's span, and **a selection is
   drawn only in the focused field** — a box of the tree's `selfill` behind
   its characters (the colour a chosen row already wears, §5m), on each line
   of a memo — so a buffer a program wrote without clearing `span` is never
   drawn wrong anywhere else.
5. **A drag in a field selects; a drag that leaves it scrolls.** On a touch
   panel a finger in a field inside a scrolling list must still scroll the
   list. So a press in the focused field selects while the pointer stays in
   the field's rows along the scrolling axis; once it is past them by the
   slop the drag becomes the list's, as it was. Across the axis — off the end
   of a one-line field — it keeps selecting, to the end.
6. **The clipboard is the host's; the copy is caller memory.** whisker has
   no clipboard and no way to reach one. The program gives the toolkit a
   buffer — `ui.clip`, `ui.clipcap` — and **Ctrl-C** copies the selection
   into it and notes **`WSK_NOTE_COPY`** (`value` its length), which the
   program hands to its host (`wh_copy`). **Ctrl-X** is COPY and then the
   selection deleted, a TEXT notice. A selection longer than the buffer is
   not copied at all — no part of it, no notice. Without a buffer, Ctrl-C and
   Ctrl-X are not used, and so come out as KEY (rule 3).
   **Ctrl-V** in a field notes **`WSK_NOTE_PASTE`**; the program asks its
   host for the clipboard (`wh_paste`) and gives it to
   **`wsk_ui_paste(ui, text, n, ...)`**, which replaces the selection **all
   or nothing**: a character the window cannot draw (§5j), or a line break
   in a one-line field, is `WSK_E_TEXT`, and text that would not fit is
   `WSK_E_BUDGET`, and the buffer is unchanged either way. Refused, not
   trimmed (D8).
7. **The host contract grows by one event and two calls.** `WH_MENU` at a
   point; `WH_MOD_*` on `key` (and on a press); `WH_KEY_MENU`;
   `int wh_copy(const char *s, int n)` and `int wh_paste(char *b, int cap)`
   — SDL's clipboard on Linux; on the web, the page's. A browser does not let
   a page read the clipboard when it likes, only in a `paste` event, so the
   page posts what was pasted and the host keeps it and turns it into Ctrl-V;
   and the host sends what is copied to the page, which writes it to the
   system clipboard where the browser allows that (a secure origin; plain
   http to a phone is not one, and is reported, not hidden).

### Profiles (§7)

Selection and the clipboard are **`WSK_NO_TEXTSEL`**, which **`WSK_PANEL`
sets** — the P4's keyboard has no Shift-arrows and its finger in a field
should scroll — and `WSK_MINIMAL` has no toolkit at all. MENU, the
modifiers, KEY and `wsk_ui_open_at` are routing, small enough to stay in
every build that has the toolkit, and are measured to say so.

### Done criteria

1. Every earlier output byte-identical; every earlier toolkit check passes
   unchanged (rule 2's promise).
2. MENU: on a button names it and is not a click; over nothing names
   nothing; on an unfocused field focuses it; off an open overlay closes it
   first; during a press, lets it go; `WSK_KEY_MENU` names the focused widget;
   `wsk_ui_open_at` hangs a menu from the point.
3. Shortcuts: an unused chord is KEY with its value, with a field focused or
   not; a plain key nobody used is still nothing (the control).
4. Selection: Shift-arrows, Home/End, Up/Down in a memo, Ctrl-A; collapse;
   replace by typing, Backspace, Delete; drawn as `selfill` boxes behind the
   right characters, on each line of a memo, only in the focused field; a
   press-and-drag and a Shift-press; a drag that leaves a field in a
   scrolling list scrolls it.
5. Clipboard: Ctrl-C, Ctrl-X (COPY then TEXT), Ctrl-V (PASTE),
   `wsk_ui_paste` and its refusals, each with the buffer unchanged; with no
   clip buffer, Ctrl-C is KEY.
6. Hosts: SDL right-click, Ctrl-chords and its clipboard; the browser's
   context menu, chords, `paste` event and copy, checked in headless Chrome
   with clipboard permission granted; `edit.c` gets a context menu — Cut,
   Copy, Paste, Select all, each **the same key fed to the toolkit**, so a
   menu command and its shortcut cannot disagree — and Ctrl-S for Save.
7. Profiles build, `WSK_PANEL` refuses nothing it used to draw, and the cost
   is measured.

### What it came to, 2026-11-14 (night)

Built the same night; criteria 1–7 met. **578 checks** in `src/run.sh
--module` (523 before): 48 in the suite, 6 at the pixels, one cost link; the
every-switch build covers **16** profiles and switches. Every output of the
commit before — 31 files — byte-identical, and every earlier toolkit check
passes unchanged, which is rule 2's promise kept: a key without modifiers is
what it always was.

- **Selection** is the caret and a `span` in the caller's buffer, drawn as
  `selfill` boxes behind the characters — one on a field, one per line on a
  memo — and only in the focused field (the control: the memo's selection is
  not drawn once the field has focus). At the pixels, every event's rows
  repainted alone equal a full redraw, and inside the box the letters are far
  lighter than it: the text is over the box, readable, which is the check an
  eye would make (the letters are anti-aliased, so no pixel is the ink
  exactly; asking for the ink was the first, wrong, version of the check).
- **The drag rule** (rule 5) is measured: a press in a field inside a
  scrolling list, dragged 33 rows up but still in the field, selects and the
  list does not move; out of its rows by more than the slop, the list
  scrolls 65.
- **The clipboard**: Ctrl-C, Ctrl-X (COPY *then* TEXT, so the copy is made
  before the text goes), Ctrl-V (PASTE); `wsk_ui_paste` refuses a character
  the window cannot draw, a line break in a one-line field, and text that
  would not fit — whole, never trimmed — and a selection longer than the
  clip buffer is not copied at all.
- **Right-click and shortcuts**: MENU names the widget, or nothing; focuses
  an unfocused field; leaves a focused one's selection for a Copy; lets a
  held press go; closes an open menu first. An unused chord is KEY, with a
  field focused or not; a plain key nobody used is still nothing.
- **The hosts**: SDL — the right button is MENU, chords and Shift where it
  means something (Shift-Enter is Enter), Alt-x is a chord and not an x, and
  the clipboard is SDL's (its own copy under the dummy driver, which is what
  the self test runs on). **Escape is now a key on SDL too**, for a menu to
  close; close the window to quit. The browser — the platform's
  `contextmenu` (a right-click, or a long press on a phone), chords, the
  `paste` event, and copies sent to the page as `C` and written with the
  Clipboard API. **In headless Chrome with clipboard permission granted, the
  whole round trip is real**: Shift-Home and Ctrl-C with real keys put
  "Hello web" on the system clipboard, read back; a real right-click opened
  the menu and its Paste pasted; a real Ctrl-V fired the browser's own paste
  event, which reached the program as Ctrl-V and replaced the selection —
  and the canvas after all of it still equals a full redraw, 0 pixels.
- **`edit.c`**: right-click a field for Cut, Copy, Paste, Select all, each
  the same key fed back to the toolkit; Ctrl-S is Save, the program's own.

**§7's question**: selection and the clipboard cost a toolkit program
**844 bytes** (`module_nest.c`, by building without them); the routing —
MENU, the modifiers, KEY — **16**, which is why it has no switch. The small
panel is **12,672** in the default (+96: a field's branch draws a
selection), **9,752** in `WSK_PANEL` (32 *less*, from folding the press
into one helper), **3,784** in `WSK_MINIMAL`, unchanged.

**Not done, and named**: undo; word-wise moves (Ctrl-Left is the program's
for now, as a KEY); double-click to select a word; a long press on the P4
(a touch program has no right button, and the toolkit has no timer — a host
with one sends MENU); file dialogs, a second window, a draggable divider;
and on a phone over plain http the browser will not let the page write the
clipboard, which the page reports in its console rather than hides.


---

## 5t. Iteration 19 — a tree's arrows, drawn rather than spelled

**Written 2026-11-14, before any code.** Matthew, having tried §5s on both
hosts: *"the tree view uses "+" and "-" instead of the arrows"* — on the
desktop window, which draws with RV-9's rasteriser and so has no `▾`/`▸`
(§5r: it says it cannot draw UTF-8, and the program fell back). Asked
whether to draw the arrow as a shape instead: *"yes... do that"*.

### The rules

1. **An arrow is a mark, not a character.** Three new values of the
   widget's existing `mark` byte: `WSK_MARK_SHUT` (▸, a closed folder),
   `WSK_MARK_OPEN` (▾) and `WSK_MARK_LEAF` (the same room, nothing drawn, so
   a file's name lines up with its folder's). No new field: a widget is
   still 64 bytes. The program sets the mark when it hands over its rows, as
   it already sets `depth` — expansion stays the program's (§5p).
2. **On a label or a button.** The mark takes a gutter of one font size —
   two characters, as `"▸ "` did — before the text, and the triangle is
   drawn in it as **one filled `<path>`** in the widget's ink, which every
   substrate draws: `/w0`, SDL (the same rasteriser), a browser. The first
   shape whisker draws that is not a rectangle, and deliberately the only
   one: a fixed triangle, not a shape language.
3. **Whole or not at all**, as text is: the triangle and its text are one
   cell for a scroll's cut (§5e).
4. **Profiles.** Disclosure marks are marks: `WSK_NO_MARKS` (and so
   `WSK_MINIMAL`) refuses them by name, `WSK_E_KIND`; a disclosure mark on
   anything but a label or a button is refused too.

### Done criteria

1. Every earlier output byte-identical.
2. The three marks: the triangle's points, the gutter, text truncated by
   two characters more; LEAF draws no path and keeps the room.
3. At the pixels through RV-9's rasteriser: the triangles are there, in the
   ink, pointing the right way — and a person looks.
4. `edit.c` draws its tree with marks on every host: the SDL window shows
   arrows, the browser the same; the browser's UTF-8 is still exercised.
5. Refusals and cost measured.

### What it came to, 2026-11-14 (late)

Built the same night; criteria 1–5 met. **594 checks** (578 before): 12 in
the suite, 3 at the pixels, one profile control. Every output of the commit
before — 33 files — byte-identical.

- **The triangle** is three points in a cell of one font size: ▸ 7/8 of its
  height wide, ▾ the same turned. In the suite its exact path; in a centred
  button the mark and text centred together; a label sized by its text is
  one font size wider marked, so it loses nothing to the mark, and a fixed
  one loses exactly two characters.
- **At the pixels through RV-9's rasteriser** — the substrate with no ▸ in
  its font — each triangle is 8 pixels broad at one end and 0 at its point,
  so it points the way it says; a leaf's cell holds no ink (the control);
  and a person looked: ▾ src, ▸ modules, names aligned under their folders.
- **`edit.c`** marks its rows instead of spelling `▾`/`+`: the desktop
  window and the browser draw the same arrows. The browser's UTF-8 is still
  exercised, by the help line (a real dash and ▸).
- **Refused by name**: on a field (`WSK_E_KIND`), and in `WSK_MINIMAL`
  (profile control: full draws 429 bytes, minimal refuses at the widget).

**§7's question**: **+420** bytes in the default for a small panel
(13,092), **+368** in `WSK_PANEL` (10,120) — the P4 gets arrows too — and
**+4** in `WSK_MINIMAL` (3,788), the refusal's wider test. More than a
triangle ought to cost, and not yet broken down by where it goes.

---

## 5u. Iteration 20 — a memo that wraps

**Written 2026-11-14, before any code**, Matthew having said *"drive on"*.
§5o's memo shows a long line by scrolling sideways, which is right for code
and wrong for a note: Studio's notes, a chat line, a comment box all wrap.
So both, chosen per memo.

### The rules

1. **Chosen per memo, in its buffer**: `wsk_buf_t.wrap`, beside `top`, the
   view's other state. 0 — every buffer so far — is §5o exactly: lines as
   typed, the view sliding sideways to the caret. 1 wraps. Not the default,
   because `source` (the code editor, still to come) must not wrap.
2. **Soft, at a space.** A line longer than the memo's width breaks after
   its last space that fits; the space is not drawn at the row's end. A
   word longer than the whole width breaks where the width ends. Nothing is
   inserted into the text: wrapping is drawing, and the buffer holds what
   was typed.
3. **Rows are what the caret moves on.** Up and Down keep the column across
   the rows of a wrapped line, Home and End are the row's ends, a tap lands
   on the row under it, and `top` counts rows — as every editor that wraps
   behaves.
4. **One implementation.** A row is found by one function given a room in
   characters; a room of 32,767 *is* a logical line, so the unwrapped memo
   runs the same code and draws byte for byte what it did.

### Done criteria

1. Every earlier output byte-identical.
2. Breaks: at the last space that fits, the space undrawn; a long word cut at
   the width; a line that fits exactly not broken; `\n` still a line.
3. Caret: Up/Down across rows keeping the column; Home/End a row's ends; the
   caret after a soft break at the next row's start; a tap on a row.
4. View: `top` in rows, following the caret as it types past the bottom.
5. Selection across rows; repaints equal a full redraw at the pixels; a
   person looks.
6. `edit.c`'s Note wraps; cost measured.

### What it came to, 2026-11-14 (later still)

Built the same night; criteria 1–6 met. **610 checks** (594 before): 14 in
the suite, 2 at the pixels. Every output of the commit before — 34 files —
byte-identical: the unwrapped memo now runs the wrapping code with a room of
32,767 and draws what it drew, which is rule 4 shown rather than claimed.

- **Breaks**: "the quick brown fox jumps" in a row of 12 is *the quick* /
  *brown fox* / *jumps*, the spaces undrawn; a 17-letter word is cut at 12;
  a line of exactly 12 is not broken; `\n` is still a line.
- **The caret on rows**: Up and Down keep the column across a wrapped line;
  End is the row's end, before the space it broke at; a caret at a soft break
  draws at the next row's start; a tap lands on its row.
- **The view in rows**: twelve words typed into five visible rows of two
  words each scroll the view to row 1, and rows 1–5 are what draws.
- **At the pixels** a sentence typed in twelve pieces wraps as it goes,
  every keystroke's rows repainted alone equal to a full redraw, and the
  buffer holds the sentence with no line break in it — wrapping is drawing.
- **`edit.c`**'s Note wraps (and holds 400 bytes now, not 80).

**§7's question**: **+108** bytes in the default (13,200), **+104** in
`WSK_PANEL` (10,224), `WSK_MINIMAL` unchanged — it has no memo.

**Not done**: End on a row broken mid-word (no space) puts the caret at the
next row's start, where it draws — the one place a caret's offset has two
positions on screen, and the simple choice was taken.

---

## 5v. Iterations 21–22 — `source`, the code editor

**Written 2026-11-14, before any code.** The one word of Studio's window
whisker could not answer (`window-gap.md` §7), and the first item of §6.1's
second bar. Matthew settled the question that decided its shape: *"yes,
colour runs from the program"* — **whisker never learns gBASIC's syntax**.

Measured first: gBASIC Studio's own files are **200–326 KB**
(`lib/studio_ui.bas` 325,773 bytes, `app/studio.bas` 208,890), and
`wsk_buf_t`'s positions were `short` — a 32 KB ceiling, a tenth of the file
Studio is written in. So the first change is not a feature.

### The rules

1. **A buffer's positions are `int`** (`cap`, `len`, `caret`, `top`,
   `span`). Nothing drawn changes; a buffer gets a few bytes bigger.
2. **Undo is the caller's memory too.** A buffer may point to a
   `wsk_undo_t` — a byte array the program gives it — and every edit the
   toolkit makes (typing, Backspace, Delete, Enter, a selection replaced, a
   cut, a paste) is recorded there as *what was removed and what was put
   in, where*. **Ctrl-Z** undoes, **Ctrl-Y** and **Ctrl-Shift-Z** redo;
   typing a run of characters is one step, as people expect. When the array
   is full the oldest steps go. No undo array, no undo: the chords stay the
   program's (§5s rule 3). `WSK_NO_UNDO`, set by `WSK_PANEL`.
3. **`WSK_SOURCE` is a memo for code.** It shares the memo's editing,
   selection and view, and differs in three things: it never wraps; it has
   a **gutter of line numbers** on its left, in the window's `bg`, so it
   reads as a column of its own; and its text is drawn in **colour runs**.
4. **Colour runs are the program's.** A buffer may point to an array of
   `wsk_ink_t { int at, len; unsigned int ink; }`, sorted, not
   overlapping — "these characters in this colour". Characters no run
   covers are in the window's ink. whisker draws each run as its own
   `<text>` at its column (monospace makes the column the position), so
   every substrate draws it, RV-9's rasteriser included. The program
   re-colours when it is told the text changed (a TEXT notice) — before it
   repaints, so a stale colour is never drawn; a run past the end of the
   text is ignored, not refused, since the text may have just got shorter.
5. **The gutter is a place to click.** A press there puts the caret at the
   start of that line, and the release notes **`WSK_NOTE_GUTTER`**, its
   `value` the line (from 0) — Studio's breakpoints.
6. **Profiles**: `WSK_NO_SOURCE`, set by `WSK_PANEL` (and implied by
   `WSK_NO_MEMO`); a source widget is refused by name without it.

### Done criteria

1. Every earlier output byte-identical (rule 1 included).
2. Undo and redo of each kind of edit, typing coalesced, the caret put
   back, a full array dropping its oldest, a new edit ending redo, and with
   no array Ctrl-Z the program's.
3. A source widget: the gutter's numbers and width, colour runs drawn as
   pieces at their columns, unsorted runs refused, stale runs ignored; long
   lines scroll sideways; the gutter's press and notice.
4. A 300 KB buffer edited and drawn — Studio's own file size.
5. At the pixels: a coloured listing through RV-9's rasteriser, a person
   looking; repaints equal a full redraw.
6. A demo whose program colours gBASIC itself, on both hosts.
7. Profiles and cost measured.

### What the first step came to, 2026-11-14: `int` positions and undo

**631 checks** (610 before): 20 in the suite. Every output of the commit
before — 35 files — byte-identical with the buffer's positions widened to
`int`.

- **Every edit goes through one primitive** now — `del` bytes at `at`
  replaced by `n` — which records the step first when the buffer has an
  undo array. Typing, Backspace, Delete, Enter, a selection typed over, a
  cut and a paste were seven pieces of code; they are seven calls.
- **Steps** are what people expect: a word and the space before it is one;
  a selection typed over is one, not a deletion and an insertion; a cut and
  a paste one each; each Backspace one. Undo puts the caret after what came
  back; an edit after an undo ends redo; a full array drops its oldest (three
  steps in 48 bytes keep two). With no array, Ctrl-Z is the program's.
- **Found on the way**: three tests set a buffer's fields one by one and
  left the rest as stack garbage — harmless until the struct grew a pointer.
  **A buffer is zeroed before its fields are set**; the struct will grow
  again. (`module_keys.c` does not, and need not: `WSK_PANEL` has neither
  undo nor selection, and a module cannot call `memset`.)
- `edit.c`'s three fields keep 2 KB of undo each.

**§7's question** (step 1): building *without* undo comes out **92 bytes larger**
for a toolkit program — the compiler inlines the one edit primitive
differently — so undo's cost is, as measured, nothing. `WSK_PANEL` +20
(10,244), from the wider positions; `WSK_MINIMAL` unchanged.

### What the second step came to, 2026-11-14: `WSK_SOURCE`

**664 checks** (631 before): 26 in the suite, 6 at the pixels, a profile
control; **19** profiles and switches build. Every earlier output
byte-identical. In a browser, **7 more** checks in headless Chrome
(`host/web/code.mjs`).

- **The widget**: a memo for code — it shares the memo's editing, selection,
  undo and view, and never wraps. A **gutter** of line numbers in the
  window's `bg`, two digits wide at least and widening as a file passes 99,
  999 lines; a press there puts the caret at the line's start and its
  release notes **GUTTER** with the line — Studio's breakpoints. The control:
  a press in the text is a click and no GUTTER.
- **Colour runs from the program**, drawn as a `<text>` per run at its
  column; gaps in the widget's ink; a piece's opening spaces not sent, its x
  says where. Runs out of order or overlapping refused; a run past the end
  ignored, since the text may just have shrunk. At the pixels through RV-9's
  rasteriser: "function" is blue and the comment green, "n * n" neither (the
  control) — measured **by hue**, because thin anti-aliased glyphs at 16 px
  put almost no pixel on their ink (two of 1,024 within 40 of it); the
  first, exact-colour version of the check was wrong, as §5s's was.
- **300 KB** — Studio's own file size: drawn with the last line's number and
  a 5-digit gutter, typed into past offset 32,767 by ten times, Home to the
  line's start. The memo's draw now walks the text once a picture, not once a
  row. The whole suite still runs in 15 ms.
- **Found, and not a source matter: `<`, `>` and `&`.** Code is full of them
  and whisker refused them in all text, because `/w0` draws `&lt;` as four
  characters (§2.4). That is a host's limit, so it became a capability:
  **`WSK_CAP_ENTITY`** — a host that decodes the three says so, and whisker
  accepts them and escapes them as it writes, in its one `<text>` emitter.
  Without the bit nothing changes, byte for byte (no `&` ever reached the
  emitter before). The browser claims it; SDL and RV-9 do not, so **the
  desktop window refuses `sample.bas`**, by name, until RV-9 decodes the
  three entities — `docs/rv9-request-entities.md` asks it to. The board tiers
  carry none of it (`WSK_NO_ENTITY`): `WSK_MINIMAL` is 3,788, as before.
- **Found in the browser: runs of spaces collapsed.** An SVG collapses them,
  `/w0` does not; indentation survived anyway (each run is placed at its
  column) but ten spaces inside a comment drew as one. `xml:space` on the
  root did nothing in Chrome — measured; `white-space:pre` in the page's
  style does — measured both ways, 450 against 369.
- **The demo, `host/linux/code.c`** (`run.sh --code`, either host): opens
  `sample.bas` or any file, colours it with gBASIC's own keyword list (from
  its lexer) — strings, comments, numbers, calls — re-colours on each TEXT
  notice before repainting, prints breakpoints from the gutter, never writes
  the file.

**§7's question**: source is **740 bytes** in the default (14,120 for a
small panel: +936 since step 1, with entities and the memo's single pass);
`WSK_PANEL` **10,284** (+40); `WSK_MINIMAL` **3,788**, unchanged.

**Left for step 3, and named**: UTF-8 in fields, memos and source —
1.2 % of gBASIC's lines; until then such a file is refused. And breakpoint
*marks* in the gutter, which the program can only print today.

### 2026-11-15: RV-9 decodes the three entities; the desktop window opens code

Passed to the RV-9 session at Matthew's word; done the same morning (rv9
`8e0ef96`, local): `drv_svgwin.c` decodes `&lt;` `&gt;` `&amp;` in text,
each one character for drawing and for `text-anchor` width, and RV-9
looked at `a &lt; b &amp; c &gt; d` drawn as `a < b & c > d`. The SDL
host compiles that file from RV-9's tree, so it now claims
`WSK_CAP_ENTITY`, and `code.c` opens `sample.bas` there. `sample.bas` went
back to ASCII (the window's font is), and the browser's UTF-8 check types
its em dash instead of reading it: 9 px for three bytes, then an é, then
two Backspaces back to where it began. The boards keep `WSK_NO_ENTITY`
until they are flashed with it.

**Found the same morning, not by any check: `host/linux/run.sh` with no
arguments refused its own panel** — four unsized buttons and a title in
172 rows, refused since D10 (2026-10-24), three weeks unnoticed because no
test started the demo. Bisected to D10, fixed by sizing the buttons, and
`host/linux/run.sh --test` now starts **every demo program** (`demo`,
`input`, `edit`, `code` on `sample.bas`, `floor`) and fails if one exits.

### What the third step came to, 2026-11-14: UTF-8 editing

Written with the code, overnight, on Matthew's "go ahead with source" — the
rule it follows was settled in §5r and is only carried through here.

**The rule: positions are bytes, columns are characters.** A buffer's
`caret`, `span`, `len` and a colour run's `at` and `len` stay byte offsets —
a program indexes its own text, and nothing it holds changes meaning. Every
place that turns a position into a place on the glass counts characters
(`wsk__chars`), and every place that turns a place back into a position
finds the byte a column starts at (`wsk__byte_of`): a field's view and
caret, a memo's row, column and Up/Down, a soft wrap's room, a click, a
selection's box, and a colour run's x. **For ASCII the two are the same
number**, which is why nothing earlier moves.

- **The caret steps a character at a time**: Left and Right over a whole
  character, Backspace and Delete take all of its bytes, so the caret is
  never inside one. **The check refuses one that is** (`WSK_E_TEXT`), and a
  colour run that starts or ends inside a character, since its `<text>`
  would split it.
- **What goes in is checked as a label is** (§5r): well-formed UTF-8 for a
  host that claims `WSK_CAP_UTF8`, ASCII for one that does not — typed text,
  a paste (all or nothing, D8: one cut off before its end is refused) and a
  buffer filled by hand, through one function (`wsk__ok_n`).
- **Undo**: a character typed is one character whatever its bytes, so `é`
  joins the word it is typed in, as `e` does.
- **Hosts**: the browser's page now sends a typed character outside the
  Basic Multilingual Plane (an emoji is two UTF-16 units, and `e.key.length`
  said 2). The SDL window claims no UTF-8 — `/w0`'s font is ASCII — so
  there, such a file is still refused, by name.

**Checks: 694** (664 before): 29 in the suite, 20 of which fail against
the previous commit's header (the other nine are controls and ASCII that
worked before), and the `-DWSK_NO_UTF8` link. In a browser: over HTTP an `é`
typed and a Backspace taking it back whole; in headless Chrome, `sample.bas`
now has an em dash on line 3, and **its line ends at x 676 — 37 + 71
characters × 9 — not at its 73 bytes' 694**: the browser's monospace advance
holds for the dash, so columns after it do not drift. An `é` typed is
exactly 9 px. Every earlier output — 37 files — byte-identical.

**§7's question**: UTF-8 costs the default **744 bytes** (14,596 for a small
panel, +476); `WSK_PANEL` **10,340** (+56 — the shared validator and the
character steps, compiled down to ASCII and ±1); `WSK_MINIMAL` **3,788**,
unchanged.

**Not done, and named**: a character's *width* is taken to be one cell. True
of the em dash in Chrome's monospace (measured above), not of CJK or most
emoji, which are two cells wide; whisker has no width table and would put
what follows them a cell early. Combining marks count as a character each.
**Counted in gBASIC's 1,568 `.bas` files, 2,035 characters beyond ASCII:**
mostly `§` (927) and `—` (639), then accented Latin, arrows, Cyrillic; **67
are wide** (日本語, 中文, 😀) **and one combining**, all in twelve test
programs (`tests/string_nul_test.bas` has 30). **Studio's own files hold
none at all.** So a gBASIC test file with 日本語 opens and edits, and its
columns after the wide characters drift by a cell each — the next step if
Studio ever has to show those files. Breakpoint marks in the gutter are
still the program's to print.

### Step 4, written before its code (2026-11-14): marks in the gutter

The last thing §5v named. Studio's gutter is not a ruler: gBASIC's Qt
backend (its `docs/qt_gui_design.md` §0.29) gives it **five categories** —
`break`, `error`, `warning`, `section` (a `▶` at each runnable section),
`note` — with a priority, so a line with two shows the higher, and a
breakpoint, the one mark a person set, wins. Read as whisker must read it:
**the categories and their priority are the program's, as colours are.**
whisker draws a mark; it does not know what a breakpoint is.

1. **A buffer may point to marks**: `wsk_gmark_t { int line; unsigned int
   ink; unsigned char shape; }`, sorted by line, **one per line** — the
   program has already applied its priority, so whisker never chooses
   between two. Lines count from 0, as the GUTTER notice's do and as every
   index in whisker does; gBASIC's lines count from 1, and the one
   conversion belongs in its backend, next to the notice it already
   converts.
2. **Three shapes, all in what every substrate draws**: `WSK_GM_DOT`, a
   filled square half the font high (a breakpoint — no circles: a
   rectangle is what `/w0` is sure of, and §5t's triangle is on purpose the
   only other shape); `WSK_GM_ARROW`, §5t's right-pointing triangle (a
   section's `▶`); `WSK_GM_BAR`, the line's whole gutter cell filled (the
   line a debugger stopped on), its number drawn over it.
3. **The column is reserved by the pointer, not by the count**: a buffer
   whose `marks` is set has a mark column one font wide at the gutter's
   left even with none in it, so the first breakpoint does not shift every
   character of the text sideways. (gBASIC's `marks: true`, for the same
   reason.)
4. **Refused**: marks out of order, two on one line, a line below 0, a
   shape whisker does not know — `WSK_E_TEXT`, as colour runs are.
   **Ignored**: a mark past the last line, since the text may just have
   shrunk (gBASIC's `qt.marks` keeps what was set for the same reason).
5. A press anywhere in the gutter, the mark column included, is still the
   GUTTER notice with its line: setting a breakpoint is the program's.

Done when: each shape drawn in its cell at its line and none elsewhere (the
control: an unmarked line has nothing in the column), the column reserved
with no marks, the refusals, a mark past the end ignored, every earlier
output byte-identical, the pixels through RV-9's rasteriser, and `code.c`
toggling a red breakpoint on a gutter click on both hosts.

### What the fourth step came to, 2026-11-14: marks

**714 checks** (694 before): 15 in the suite, 5 at the pixels. Every
earlier output — 37 files — byte-identical; the new picture is
`source_marks.ppm`. In headless Chrome, **2 more** (`code.mjs`, 11 now).

- As written, nothing changed in the building. Each shape lands in its cell
  at its line, and the unmarked lines' cells are empty (the control); the
  column is reserved by the pointer, so the text moves from x 34 to 50 when
  the program first gives marks and never again; two on a line, out of
  order, below 0, or an unknown shape refused; past the end ignored;
  scrolled, only the lines in view are marked, found by one binary search a
  picture, as colour runs are.
- **At the pixels through RV-9's rasteriser**: the breakpoint's square is
  all 64 of its pixels red — a rectangle, so exact colour is a fair check
  here, unlike glyphs; the arrow green by hue; the bar 750 of its 800
  pixels, the rest the line number drawn over it. Looked at, zoomed: the
  picture reads as an editor's gutter. Looking found a fault, in the
  picture's own program: it had overwritten the `!` the test typed rather
  than removed it, so every colour run sat a character early — "function"
  drawn with its `n` uncoloured. Every check passed on that picture; the
  checks look at runs' starts, and the fault was at their ends.
- §5t's triangle now takes a mark and an ink, not a widget, so the tree's
  arrow and the gutter's are one function.
- **`code.c` draws its breakpoints**: a gutter click toggles a red square
  (and still prints it). In Chrome: 81 red pixels by line 10 after the
  click, none by line 9, none by line 10 after a second click.
  Breakpoints stay on their line numbers as text is inserted above them —
  following the text is the program's job, and that demo does not do it.

**§7's question**: marks cost **408 bytes** in the default (15,004 for a
small panel; source is 1,296 in all). `WSK_PANEL` 10,340 and `WSK_MINIMAL`
3,788, unchanged — neither has source.

**`source` is now everything §5v's done criteria named.** Not done, and not
asked yet: a whole-line highlight in the text (a debugger's current line is
a gutter bar here), wide characters (step 3's note), and marks that follow
edits.

## 5w. Iteration 23 — words: Ctrl-arrows, Ctrl-Backspace, double-click

**Written 2026-11-14, before its code**, overnight, under Matthew's "and
whatever else you can do". The code editor of §5v moves a character at a
time; every desktop editor a person has used moves a word with Ctrl, and
selects one with a double-click. Small, and the difference between an editor
and a text box.

1. **A word** is a run of letters, digits, `_` and any character beyond
   ASCII (so `é` and `日本` are inside words, not between them); a run of
   other marks (`:=`, `"(`) is a word of its own; spaces separate them. A
   line break is a space to Ctrl's moves, and a wall to a double-click.
2. **Ctrl-Left** goes back over spaces, then to the start of the word
   before; **Ctrl-Right** over spaces, then to the end of the word after —
   each lands on a word's edge, both ways, as VS Code does. With Shift they
   extend the selection, as every move does (§5s rule 4).
3. **Ctrl-Backspace** and **Ctrl-Delete** delete what Ctrl-Left and
   Ctrl-Right would have moved over — a selection instead, if there is one —
   as one undo step.
4. **Ctrl-Home** and **Ctrl-End**: the start and end of the whole text. In a
   memo or source, Home and End are the line's; in a field they were the
   text's already.
5. **A double-click selects the word under it; a triple-click, its line**
   (as typed, without its break). The *host* counts clicks — the platform
   owns double-click timing and distance, and SDL and the browser both
   report a count — and says so on the press: **`d` on a DOWN is the click
   count** (0 or 1, a single). `d` was the wheel's alone, so no event
   struct grows, and a host that counts nothing sends 0, a single click.
6. These chords become the focused field's: until now they reached the
   program as KEY notices (§5s rule 3), and with no field focused they still
   do. **`WSK_NO_WORDS`**, set by `WSK_PANEL` — the P4's keyboard has no
   Ctrl, and a finger no double-click.

Done when: each move, from inside a word, from its edge, over spaces, over
marks, over a line break, at either end of the text; extending with Shift;
both deletions and their undo; double- and triple-click in a field and a
memo, and a single click (the control) selecting nothing; UTF-8 inside a
word; every earlier output byte-identical; both hosts sending the count, and
a double-click in Chrome selecting a word that Ctrl-C then copies.

### What it came to, 2026-11-15

**748 checks** (714 before): 33 in the suite — **28 fail against the
previous header**, the other five are controls and things that held before
(a single click, Home in a memo, the chords with no field focused) — and
the `-DWSK_NO_WORDS` link; **20** profiles and switches build. Every earlier
output — 38 files — byte-identical. The Linux host adds 2 (41): SDL's own
click count reaches the press, and an uncounted press is 0. In headless
Chrome, 3 more (`code.mjs`, 14): a real double-click selects `powers` and
Ctrl-C copies it, a triple-click its line, Ctrl-Shift-Left three times from
a line's end selects `(n)`.

- **Found by the browser check, which failed first: a pointerdown's
  `detail` is always 0** in Chrome 156 — measured, three presses with click
  counts 1, 2, 3 gave pointerdown 0, 0, 0 and mousedown 1, 2, 3. So the
  page sends a *mouse's* press from mousedown, and a finger's or a pen's
  from pointerdown as a single, as before. The HTTP checks could not see
  this; only a real browser could.
- **Found by the suite: a word move must drop a selection itself.** Ctrl's
  chords are marked *used* so they do not reach the program as KEY notices,
  and *used* is also what keeps a selection through Ctrl-A and Ctrl-C — so
  Ctrl-Right without Shift kept one. It lets it go in its own branch now.
- **A double-click's word survives jitter**: the toolkit keeps the word
  (`ui.wa`, `ui.wz`), so a pointer moving a pixel before the release does not
  shrink the selection to a character, and a drag after it grows the
  selection out from whichever end of the word it leaves by.
- Double-clicking past a line's end selects the word the line ends with,
  as editors do; on an empty line, nothing.

**§7's question, and a measurement that is not one.** `module_nest.c`
built without words is **44 bytes** smaller — but that program has no
editable field, so the compiler drops most of what words add; a floor, not
the price (undo's 28 there has the same flaw, and §5v step 1's "92 bytes
larger without it" likely the same cause). Natively at `-Os`, `code.c` — an
editor — is **845 bytes** smaller without words (and 1,224 without UTF-8).
No RV-9 module edits text with a keyboard, so there is no board figure to
take, and the board tiers carry none of it: `WSK_PANEL` 10,340,
`WSK_MINIMAL` 3,788, both unchanged; the default's small panel, 15,004,
unchanged too — it has no toolkit.

## 5x. Iteration 24 — a divider a person can drag

**Written 2026-11-15, before its code.** First of the three interactions
`window-gap.md` §8 leaves: Studio's window *is* a split — navigator,
editor, output — and whisker's panes are fixed by their weights.

1. **The sizes are the caller's, beside the tree.** A stack may point to
   `short *sizes`, one per item, writable, as `scroll` is (D5): an item
   whose entry is above 0 is that many pixels along the axis, its `size`
   and `weight` set aside. Zero, or no array, and nothing changes — the
   widget, which may be in flash, is never written.
2. **`WSK_DIVIDER` is a widget**, a thin bar between two items, drawn as
   its fill (a separator that can be held). Its `size` is its thickness.
3. **A drag on it moves the boundary.** The toolkit resizes the pane
   *before* the divider — unless that pane is weighted and the one after
   is fixed, when it resizes the one after (Studio's output pane under a
   weighted editor). A weighted pane resized becomes fixed (its entry in
   `sizes`), and the weighted rest takes up the difference; between two
   fixed panes, one grows as the other shrinks.
4. **Clamped, never refused**: a dragged pane is at least two lines of the
   font high (or wide), and so is whatever a weight still shares; a drag
   past that stops there. The divider follows the pointer up to the clamp.
5. **What it tells**: `WSK_NOTE_SPLIT` on each change — the divider, and the
   new extent of the pane it moved — so a program can keep a layout across
   runs; the rows to repaint are the stack's. A press on a divider is not
   a click, and is not a scroll.
6. **Refused**: a divider at either end of a stack (nothing on one side),
   in a wrapping stack or a table's row (their layout is not a list of
   extents) — `WSK_E_KIND`. `WSK_NO_SPLIT`, set by `WSK_PANEL` and
   `WSK_MINIMAL`; a divider refused by name there.

Not here: the pointer changing shape over a divider (a host's cursor, and
no host has a cursor call), and a divider moved from the keyboard.

Done when: sizes moving layout, byte-identical with no array; each case of
rule 3 by drag, the clamps both ways, the notice, the refusals, no click; a
picture through RV-9's rasteriser; `edit.c` or `code.c` split by a divider a
person can drag on both hosts, and in Chrome a real drag moving it.

### What it came to, 2026-11-15

**774 checks** (748 before): 23 in the suite, 3 at the pixels, and the
`-DWSK_NO_SPLIT` link; **21** profiles and switches build. Every earlier
output — 38 files — byte-identical, **after one fix the comparison
forced**. In headless Chrome, one more (`code.mjs`, 15).

- **As written, with one addition**: a divider in a stack with no `sizes`
  is refused too (`WSK_E_KIND`) — it could not move anything, and a bar that
  does nothing when held is the silent kind of wrong.
- **Each case of rule 3 by drag**: a fixed pane before grows (30 px: 100 to
  130, the divider at 134 under the pointer); a fixed pane after a weighted
  one moves inversely; two weighted panes — the first becomes fixed at its
  width; two fixed — one grows as the other shrinks, their total kept.
  Clamps: 32 px (two lines of a 16-px font) for the pane and for what a
  weight shares; past a clamp, no notice and nothing to repaint. The
  release is not a click; a move after it moves nothing (the control).
  Nested: SPLIT names the nested stack, as every notice names its tree.
- **At the pixels through RV-9's rasteriser**: the bar every pixel its
  colour at 88; dragged 60, every pixel at 148 and none left at 88; the rows
  the drag named, repainted alone, equal a full redraw. Looked at.
- **Found by the byte comparison, passed by every check: a dangling
  `else`.** The divider's branch was first placed between the selection's
  `} else` and the box it guards (§5m), so the `else` took the divider and
  every chosen button's plain box was drawn over its selection fill.
  `check_select.ppm` moved — 8,008 pixels, the "Third" row orange to blue —
  and the picture's own check passed, because it compares a banded repaint
  with a full redraw and both were wrong the same way. Fixed by placing the
  branch before the selection, and **a check that fails on the broken
  ordering** now guards it (measured both ways).
- **`code.c`** has an output pane under the code with a divider between
  (Studio's shape); what the program says goes there. In Chrome, a real
  mouse drags it 100 px up: the output pane 220 high, the bar's colour at
  y 373 and not at 473. The pane's size on each step goes to stdout, not
  into the pane — every pixel of a drag would fill it.

**§7's question**: dividers cost **852 bytes** in a toolkit program
(`module_nest.c` — which has none, so this one is the layout's `sizes` and
the drag together, not a floor like words' 44); the default's small panel
**15,196** (+192, the layout's share); `WSK_PANEL` **10,344** (+4, the
weight read through one helper); `WSK_MINIMAL` **3,788**, unchanged.

## 5y. Iteration 25 — the keyboard in a menu

**Written 2026-11-15, before its code.** The second interaction
`window-gap.md` §8 leaves: a `choice` and a menu open and close, and are
chosen from, by a pointer only. A person with a hand on the keyboard expects
Down, Down, Enter.

1. **While an overlay is open, Up, Down, Home, End and Enter are its** —
   not the focused field's: Down in an open menu over a memo must not move
   the memo's caret. Escape already closes it (§5l).
2. **A highlight walks the overlay's buttons**: Down to the next, Up to the
   one before, wrapping at the ends; Home and End the first and last. Labels
   and separators in a menu are passed over. With no highlight, Down starts
   at the first button and Up at the last. Opening an overlay — by any means
   — starts with none.
3. **Drawn as keyboard focus is everywhere else**: §5m's ring of thin
   rectangles, on the highlighted button. The window's own focus is not
   touched — the field a menu was opened over keeps its caret and gets it
   back when the menu closes.
4. **Enter chooses**: CLICK on the highlighted button, then CLOSE — exactly
   what a click on it gives, so a program cannot tell which hand chose.
   With no highlight, Enter does nothing (and is still the menu's).
5. **A menu that scrolls** keeps the highlight in view: its `scroll` moves
   as little as shows the button whole.
6. The highlight is a `short` on the root (`ohi`), the caller's, beside
   `over` — drawing needs it and drawing has only the tree.
   **`WSK_NO_MENUKEYS`**, set by `WSK_PANEL` (no arrow keys on the P4's
   keyboard) and implied by `WSK_NO_OVER`.

Done when: each key, wrapping both ways, passing a label, Enter's two
notices matching a click's, Enter with no highlight, a field under the menu
untouched by Down (the control: with the menu closed, Down moves its
caret), the ring drawn and gone on close, a scrolling menu following, every
earlier output byte-identical, and in Chrome a menu chosen from the
keyboard.

### What it came to, 2026-11-15

**793 checks** (774 before): 18 in the suite and the `-DWSK_NO_MENUKEYS`
link; **22** profiles and switches build. Every earlier output — 39 files —
byte-identical. In headless Chrome, one more (19): Ctrl-S opens `edit.c`'s
Save menu, Down reaches "Save now" — the picture shows the ring on it — and
Enter chooses it, the program printing the same `click save-now` a click
prints.

- As written. The first draft of the ring check guessed the ring's
  rectangles at the button's edge; §5m draws them two pixels in. The check
  was wrong, not the ring.
- With the menu closed, Down moves the memo's caret (the control); open, the
  caret does not move, and after Enter closes it the memo has focus and
  Down is its own again. Enter with nothing reached does nothing, and does
  not reach the memo either — no line break.
- A six-item menu scrolling in a 200-px screen: Down to the sixth scrolls
  until it is whole; Home scrolls back to 0.

**§7's question**: 32 bytes to `module_nest.c` (a floor: it opens no menu
from the keyboard); the default's small panel **15,220** (+24 — the
overlay's ring and the reset on close); `WSK_PANEL` **10,344** and
`WSK_MINIMAL` **3,788**, unchanged.

---


## 5z. Iteration 26 — a list or a world from the keyboard (proposed, then decided: A)

**Written 2026-11-15**, after §5y gave menus their keys. Lists and trees —
Studio's navigator, a table's rows, `edit.c`'s file tree — are chosen from
with a pointer only. Every desktop list moves with Up and Down. It is not
built, because the obvious design **changes what Tab does today**, and that
is a choice, not an arithmetic:

- **A. The list is one Tab stop.** Tab reaches a selecting stack as a whole;
  Up, Down, Home, End and Page Up/Down move its `sel` (scrolling it into
  view); Enter is a CLICK on the chosen row. Its rows stop being Tab stops
  of their own — today a list of buttons is one stop per button, so a
  50-row list is 50 Tabs. This is what every desktop toolkit does, and it
  moves existing behaviour: §5m's tests Tab through a list's buttons, and
  `edit.c`'s table (rows of labels) would become reachable where it is not
  now.
- **B. Roving focus, nothing moved.** Tab stays as it is; when focus is on
  a button inside a selecting stack, Up and Down move focus *and* the choice
  to the row before or after. No existing behaviour changes — but a table
  whose rows are stacks of labels has no button to focus, so it stays
  unreachable from the keyboard.

**Recommendation: A**, as a deliberate, listed change of §5m's Tab order —
it is the one that reaches tables, and the one a person expects. The cost
to §5m's tests is a few lines; the cost of B is that Studio's main views
stay mouse-only. Whichever is chosen, `WSK_NO_LISTKEYS` in `WSK_PANEL`.

**Decided 2026-11-15, A** — Matthew: *"a list or tree should be one tab
stop but up/down arrow keys could work within."* And in the same message
he tried the arrow keys on the conference floor and nothing happened, so
**a world is one stop too**, by the same rule.

### What it came to, 2026-11-15

1. **One stop**: a stack holding a selecting list or a world is reached by
   Tab as a whole, and what is inside it is not; it wears §5m's ring. A
   program may give it focus by id (`wsk_ui_focus`) — the floor demo does,
   so the arrows work from the start.
2. **A list**: Up, Down, Home, End move its choice (SELECT), kept whole in
   sight when it scrolls; Enter is a CLICK on the chosen row.
3. **A world**: the arrows pan an eighth of the view; `+` (or `=`) and `-`
   zoom a quarter about the view's middle (VIEW).
4. **Deliberate rebaseline**: §5m's check "Tab goes on into the list,
   depth first" now reads "Tab goes on to the list — one stop", and a new
   one that the next Tab is round to the first widget.
5. **`WSK_NO_LISTKEYS`**, in `WSK_PANEL`; implied by `WSK_NO_FIELD` (Tab's
   walk is the fields'), `WSK_NO_NEST` and `WSK_NO_INPUT`.

19 checks in the suite (a scrolling list of five, scrolled 20 to show row
3 and 50 for the last; a world panned 40 and 13, zoomed to 320/256 with the
view's middle held at 160,55; controls for Left in a list and other typing
in a world); in Chrome, the floor's arrows and `-`. **895 checks**; every
earlier output byte-identical (41 files); board tiers unchanged.

## 6. What would have to be true before gBASIC took this

Recorded so that the bar is set now, while nothing is invested, rather than
argued later when something is:

- whisker runs a real RV-9 interface on real hardware, and somebody uses it.
- The two functions are stable enough that gBASIC's renderer seam can be written
  against them without a version negotiation.
- ~~A Linux host for the contract exists and is small~~ — **done, 2026-10-01**:
  `host/linux`, **276 lines**, of which 62 are the contract. A window, a blit
  and a point, over RV-9's own rasteriser, so what it draws is what the board
  draws. It needs SDL2 for the window and nothing else; no toolkit, and no
  widget on that side of the seam. The bar was that it be small, and 276 lines
  is the number rather than the adjective.

If those are not true, the right answer is that whisker served RV-9 and gBASIC
kept its toolkit — GTK when this was written, Qt since 2026-10-22. That is a success, not a failure: the reason for a separate project is
to make *not* adopting it cheap.

### 6.1 Two bars now, since 2026-11-14 (D22)

The bar above was for gBASIC **taking** whisker at all, and most of it is met:
whisker runs real interfaces on the P4 that a person used (`wkeys`, `wnest`,
`wpiano`), and the Linux host and the browser host (§5k) both exist. Matthew
has since set a longer aim, in two steps:

> *"It would be best for a gBASIC programmer to learn one way to write GUI
> apps that works across both"* — and — *"one day, we might replace Qt with
> whisker if it becomes good enough and there is no longer any reason for
> Qt. One binary would be nice."*

**Bar 1 — one way to write a GUI, on either backend.** Met when a gBASIC
program written against the neutral API (`docs/gbasic-ui-proposal.md`) runs
**unchanged** on Qt and on whisker, for the programs most people write —
forms, tables, trees, menus, a memo — checked by running the same program
under both and comparing what each says the window holds. Mostly gBASIC's
work (the neutral API, and a split of its `qt` module into a front and a
backend); whisker's part is a backend over the parts it has.

**Bar 2 — no reason left for Qt.** Met when all four hold, each checkable:

1. **Studio runs on whisker** in daily use — which means `source`, the code
   editor (the one word of Studio's twenty-five still unanswered,
   `window-gap.md` §7).
2. **Text is complete on a desktop**: proportional fonts, Unicode (Studio's
   own `▾`/`▸` among it), selection with the pointer, the clipboard, undo,
   and input methods for scripts typed by composition.
   *Since 2026-11-14: Unicode drawn where a host can (§5r — not yet edited
   in a field); selection with the pointer and keys, and the clipboard
   (§5s). Left: proportional fonts, undo, input methods, Unicode in fields.*
3. **A desktop's plumbing**: right-click, shortcuts, file dialogs, more than
   one window, a draggable divider.
   *Since 2026-11-14: right-click and shortcuts (§5s). Left: file dialogs,
   more than one window, a draggable divider.*
4. **Accessibility is decided** — screen readers, the one place Qt's decades
   are hardest to match: whisker grows it, or gBASIC decides in writing that
   its GUI programs can do without it.

**Recounted 2026-11-16** (`docs/ui-backend-gap.md`, after §5ah): item 3
is **met** — file dialogs (§5ae), several windows (§5af), the divider
(§5x), and docking and tabs besides. Item 2 has undo and UTF-8 editing
(§5v); left are proportional fonts, Unicode on the desktop host, input
methods, and **tab characters, which a memo refuses** (measured). Item 1
has every window word; left are the `highlighting` and `notebook`
groups. Item 4 is **decided** (D24): MCP first — a gBASIC program's
tools, a window describable to them — and whisker's own colours gated
for contrast and colour vision. **Bar 1** is now one piece of code and its
measure: gBASIC built the rename, one vocabulary, the 148-member backend
table and `ui.can` (its `ui_design.md`), and a `ui_whisker.c` — a
retained model over whisker, gBASIC's code — waits on gBASIC's step 6,
the contract suites.

When all four hold, switching the default backend is a small change, and a
gBASIC GUI program is **one static binary** — whisker is C with no
dependencies, and its desktop host needs SDL, which links statically; or no
windowing library at all, through the browser host (§5k). Until then Qt is
the default and whisker earns its place by the things Qt cannot do: a static
binary, any browser, an RV-9 board.

---

## 7. Profiles — one renderer, and what a small host may leave out

**Why this section exists.** Matthew, 2026-10-02: *"I want to ensure that at
least a scaled down basic version can run on the C5 but also for gBASIC (and
maybe other things) on larger systems."* Those are the two ends of §2.8's
table, and until now whisker had only checked the large one.

### 7.1 The large end is already reached

gBASIC's declarative `gui` names exactly five component kinds — counted across
its documents and examples, not estimated: `label`, `button`, `input`, `vert`
and `horiz`. whisker has all five: `WSK_LABEL`, `WSK_BUTTON`, `WSK_FIELD`, and
`WSK_COL`/`WSK_ROW` stacks composed into one document (§5c). `gbasic-gap.md`
said the gap was one widget; that widget is built, and nothing in `gui` is
left over. What remains before gBASIC takes this is §6's bar, which is about
evidence and stability rather than about missing widgets.

**Stale since 2026-10-22:** `gui` was removed with GTK. gBASIC's `window`
declaration has far more than five kinds (`table`, `tabs`, `cells`, `text`,
`memo`, `choice`, `source`, dialogs and menus among them), so "the large end is
already reached" is not true of gBASIC as it now is. **Recounted the same
day in `window-gap.md`**: Studio's record uses 25 words and whisker answers 15.

So the work is the **small** end, and the question is sharper than it looks:
not *can* the C5 run whisker — it does — but **does it pay for the parts it
cannot use?**

### 7.2 It did, and the measurement says where

`tools/evidence/profiles/` builds the smallest honest whisker program — a
label and two buttons, written to `/w0` once — and prices what it carries:

| | bytes | saved |
|---|---|---|
| full, the default | 3,272 | |
| `-DWSK_NO_MARKS` | 2,984 | 288 |
| `-DWSK_NO_FIELD` | 2,908 | 364 |
| `-DWSK_MINIMAL`, both | **2,604** | **668 — 20 %** |

**`-DWSK_NO_MARKS` buys something larger than its 288 bytes, found on
2026-10-03.** Corner marks are the only `<path>` whisker emits, and a document
containing a path costs RV-9's renderer a 624-byte frame it otherwise never
enters — worth about **a kilobyte of declared stack** between two real
programs. Compiling marks out turns "this document happens to have no path" into
a property of the binary. See §5's note on the writer's stack. **Stack is the
scarcer resource of the two**, so for a host that does not need a pressed-button
mark this is the profile's main benefit rather than a side effect.

That program draws no field and marks nothing, and carried both anyway.

**But the larger half of the answer is what it never carried.** Every function
here is `static inline`, so an entry point the caller does not name is never
emitted: `wsk_hit`, `wsk_compose`, `wsk_rows`, `wsk_render_clipped`,
`wsk_part` and `wsk_field_view` are all **absent** from that binary, checked
by `nm` rather than assumed. whisker already scales down by linkage for
everything a caller can decline to call.

**What it cannot decline is a branch inside the per-widget loop**, which every
caller links whatever it draws — the kind test that chooses between a field
and a label, and the mark test. The linker cannot drop a branch; it can only
drop a section nothing reaches.

### 7.3 So the mechanism is the preprocessor, and that is forced

A dispatch table would make those two droppable like everything else. **A
dispatch table is precisely what an RV-9 module may not have** (§4.1): it is
addresses in rodata, it fails the double-link, and it cost RV-9 a working
module a rewrite twice before whisker existed. The preprocessor is what is
left — not a taste, and worth saying so, because a reader who has used a
widget set will reach for the table first.

```
-DWSK_MINIMAL     label, button, stacks, hit, bands: what the C5 needs
-DWSK_NO_FIELD    drop the text field       (364 bytes)
-DWSK_NO_MARKS    drop the corner marks     (288 bytes)
```

**The default is everything, and a host opts *down*.** That is §2.8's rule
applied to the build: a large host configures nothing, and nobody pays for the
C5's limits unless they are on the C5. The inverse — a minimal core that hosts
opt *into* — would make the common case the configured one and would put the
small board in charge of the model again.

### 7.4 Two properties, and they are gates rather than intentions

A profile system is where a widget library quietly becomes two widget
libraries, so the two things that must stay true are checked in `src/run.sh`
and not merely intended:

1. **A reduced build draws identically.** The same panel compiled both ways is
   diffed **byte for byte**. If it ever differs, D2 is gone — "one
   implementation, not a specification and two" — and the failure would be a
   widget hit-tested in one place and drawn in another, on whichever host
   happened to be built small.
2. **It refuses what it lacks, naming the widget** — `WSK_E_KIND`, from
   `wsk_check`, before a byte is written. It never substitutes. A field
   silently drawn as a label is exactly the silent-wrong-answer shape this
   project keeps finding in substrates (§2.3's `MAX_CONTOURS`), and it would
   be worse here because whisker would be the one doing it.

The refusals are also the **control** on the first property: without them, a
reduced build could satisfy "byte for byte" by drawing a field as a label and
saying nothing. `WSK_FIELD`'s enum value never moves between profiles either —
a reduced build refuses it, it does not renumber around it — so a panel, an id
and a golden mean the same thing whatever whisker was compiled with.

### 7.5 What this does and does not settle

It is the mechanism D6 already called for: *"a whisker binding must report
which widgets its host supports rather than drawing a keyboard that cannot be
used."* D6 settled *which* hosts get `input`; this settles *how* a host that
does not get it avoids paying for it.

**Not settled, and deliberately:** whether the axes stay these two. Each new
widget kind adds a branch to the same loop and so arrives with the same
question — and the right answer may eventually be that the small profile is
the one with a name and a documented widget set, rather than a list of
subtractions. That is a decision to make when there is a third axis, not now,
on one data point.

**Also not a goal: shrinking the C5 build further.** 2,604 bytes of a ~39 KB
program budget is not where a C5 program runs out of room; `SRC_MAX` and the
stack (§5) are. The point of this section is that a host does not carry a
widget it was told it cannot have — a correctness and honesty property that
happens to save bytes, not a byte optimisation.

---

## 8. The toolkit — whisker as a complete GUI system

**Written 2026-11-11. Proposed, nothing built.** D16 is the decision behind
it; this section is the design that decision asks for, written before any
code as the conventions require. Where it says *propose*, it may be wrong.

### 8.1 What changed

Matthew, the same day `wscroll` first ran on the P4:

> *"I was wanting whisker to become a complete GUI system."*
> *"I would like whisker to work on those tiny devices for what it can do — at
> least presentation but also on the P4 with touch controls and ultimately on
> desktops to include as an alternative for Qt in gBASIC."*

Until now whisker was two pure functions and said "nothing else" in its first
paragraph. That was the right start and it is the wrong finish: every program
that scrolls has to turn a finger into an offset itself (`wscroll` spends about
twenty lines on it), every program with a field carries a typing loop
(`host/linux/input.c`), and a widget never tells anyone what happened to it —
the program has to work it out from a point. A toolkit is the layer that does
those once.

### 8.2 Three layers, three tiers

| layer | what it does | state | C5 (presentation) | P4 (touch) | desktop |
|---|---|---|---|---|---|
| **1. drawing** — built, §5–§5e | a tree becomes SVG; a point becomes a widget | none | **yes** | yes | yes |
| **2. toolkit** — this section | an input event updates the widgets and says what changed, and which rows to repaint | the caller's structs, updated in place | **no** | yes | yes |
| **3. host** — one per platform | reads the device, runs the loop, owns the window | the host's | RV-9 module | RV-9 module | SDL; the gBASIC backend |

A tier is a set of layers, and the line between them is **hardware**, as D6
drew it: a device with nothing to press compiles layer 2 out. That is D8's
mechanism with one more switch — **`WSK_NO_INPUT`**, defined by
`WSK_MINIMAL` — and D8's rules hold: the default is everything, a reduced
build draws byte-identically, and a call into what it lacks is refused by
name rather than quietly ignored.

### 8.3 What survives, and what does not

- **D5 survives in the form that mattered.** Its argument was that a tree
  retained *inside* whisker is a third copy that can disagree with the host's
  and the application's. The toolkit retains nothing either: its state —
  which button is held, where a drag started, which field has focus, where the
  caret is — lives in a struct **the caller allocates**, and the widgets it
  changes are the caller's array. whisker still allocates nothing and keeps no
  static data, which the module rules demand anyway.
- **What does not survive is "the caller decides everything".** In the
  toolkit a scrolling list moves when it is dragged and *reports* that it
  moved; a field takes a key and reports its new text. The program reads what
  changed instead of deriving it. That is §5e's choice 1, restated (D16a).
- **D2, D4, D8, D10–D15 are untouched.** One implementation; the id is the
  address, so a notice names a widget by id; refuse, never substitute.
- **The module rules bind layer 2 like layer 1.** That rules out the usual
  shape of a toolkit — a table of handlers, callbacks registered per widget —
  and is the reason for §8.5.

### 8.4 An event in

One struct, the same on every host, so a host's whole job is translation:

    typedef struct {
        unsigned char kind;    /* WSK_EV_DOWN, _MOVE, _UP, _WHEEL, _KEY, _TEXT */
        short x, y;            /* device pixels: pointer events, and the wheel's target */
        short d;               /* wheel: pixels along the stack's axis */
        unsigned short key;    /* WSK_KEY_TAB, _ENTER, _LEFT ... for _KEY */
        char  text[8];         /* one character, UTF-8, for _TEXT */
        unsigned int ms;       /* when the device saw it */
    } wsk_event_t;

**Touch and the mouse are the same three events** — D7 already found a click
and a tap are both one point, and the P4's five contacts are used as one.
Right-click and multi-touch are left out of the first version and named as
such, not forgotten (right-click arrived in §5s, as an event of its own). `_KEY` is a key that means something to a widget;
`_TEXT` is a character typed, so a host's keyboard layout stays the host's
business (the reason `input.c` keeps its keymap outside whisker).

### 8.5 What changed, out

    typedef struct {
        unsigned char kind;    /* WSK_NOTE_CLICK, _SCROLL, _TEXT, _SELECT, _FOCUS */
        unsigned char stack;   /* which stack */
        short         item;    /* which widget in it */
        int           value;   /* the new scroll, selection, caret ... */
    } wsk_note_t;

    int wsk_feed(wsk_ui_t *ui, const wsk_event_t *ev,
                 wsk_note_t *note, int max, short *y0, short *y1);

**Proposed: notices returned, not callbacks.** The program passes an event
and an array; `wsk_feed` returns how many things changed and the rows that
need repainting, and the program does what it likes with them. Three reasons,
in order of weight:

1. It is the shape gBASIC's `window` already has: a backend reports events to
   the program, and gBASIC's Qt backend turns Qt's signals into exactly this.
2. It obeys the module rules with nothing to prove — a function pointer may be
   *passed*, but a stack of them per widget is the table §4.1 forbids.
3. It keeps the order of things visible: the widget has changed, the program
   is told, the program decides what else changes, the host repaints once.

Callbacks can be built *on* this, in a host that can afford them; the other
way round cannot.

**The repaint comes back with the notice.** `y0..y1` is the union of every row
the event changed — a pressed button, a scrolled pane, a field's line — so
the host makes one banded repaint per event and the program never calls
`wsk_rows` itself. That is layer 1's machinery (`wsk_rows`, `wsk_area_rows`,
`wsk_doc_rows`) used where it belongs.

### 8.6 The toolkit's state

    typedef struct {
        wsk_tree_t   *stack;   /* the caller's stacks, drawn in order */
        int           n;
        wsk_widget_t *item[...]; /* mutable widgets -- see below */
        /* pointer: down?, where, which widget, dragging?, scroll at down */
        /* focus: which stack and widget; caret in the focused field */
    } wsk_ui_t;

One structural change is needed in layer 1: `wsk_tree_t.item` is
`const wsk_widget_t *`, so that a panel can live in rodata. A toolkit changes
widgets — a mark when held, the text of a field — so it needs the caller's
*mutable* copy, which every interactive program already makes with
`wsk_clone`. The toolkit takes that copy; layer 1 keeps reading through the
const pointer. To be settled in the first iteration, by building it.

New widget state, for the same reason: a selected row, a checked box, a
caret position. Today a caret is a mark and its position is "the end". Each
is a field in `wsk_widget_t`, so each costs every widget a few bytes — §7's
question, asked as each arrives.

### 8.7 Focus and the keyboard

D9 said *never build a focus model*, and D16 narrows that to the C5. A
desktop and a P4 with a keyboard need it: one widget has focus, Tab moves it,
a key goes to it, and the focused widget is marked. **Focus order is
declaration order** — which D0 kept stable for exactly this. A tap or a click
moves focus to what it hit. Focus is toolkit state (§8.6), so the C5 build
does not contain it.

### 8.8 What "complete" means, so that it ends

**gBASIC Studio's window running on whisker.** That is checkable, it is the
user the charter names, and `window-gap.md` already measured it: 25 widget
words, 16 answered. What remains, grouped by the layer that owns it:

- **toolkit (layer 2):** press and click; drag-scroll and the wheel; field
  editing (moved out of `input.c`); focus and Tab; `check`; selection in a
  list.
- **drawing (layer 1):** `check`'s mark; `table` and `tree` as scrolling
  stacks of rows; overlays for `choice`, `menu`, `popup` — the one design
  question in layer 1 still open (`window-gap.md` §3); `memo` as a viewer,
  then an editor; `source`, last.
- **host (layer 3):** a desktop host with mouse, wheel and keyboard — the SDL
  host grows into it; the clipboard; dialogs; more than one window;
  proportional text, which is the host's to measure (§2.8) and is the largest
  thing a desktop asks that `/w0` never did.

### 8.9 Order of building

Each a working product, as the conventions ask, and each **proved by an
existing program shrinking onto it** — the same behaviour from less code is
the test that the toolkit did what the program used to.

1. **The toolkit's first iteration — `wsk_feed` with press, click and
   drag-scroll** (iterations 6 and 7 became nesting and wrap, §5f and §5g,
   when §9.9 put layout first). `wtap` and
   `wscroll` are rewritten on it, and must behave identically: the same taps
   named, the same drags ending on the same rows (`tools/evidence/drag/`
   already scripts a finger, so the comparison is mechanical). The SDL host
   gets the wheel.
2. **Then the field and focus.** `input.c`'s typing loop moves into
   the toolkit; Tab, a focus mark, `_KEY` and `_TEXT`.
3. **Then `check`, and selection in a list.**
4. **Overlays** — a design section of their own first, because they touch
   layer 1's model rather than adding a branch to it.
5. **`table`, `tree`, `memo` as a viewer**; then the gBASIC backend, measured
   against Studio's record.

### 8.10 Done criteria for the toolkit's first iteration

1. `wsk_feed` exists, with `wsk_event_t`, `wsk_note_t` and `wsk_ui_t`, in
   the default profile; `WSK_MINIMAL` compiles it out and a reduced build
   still draws byte-identically (§7.4's gate).
2. A press marks the button and repaints its rows; a release over it notices
   `_CLICK`; a release elsewhere does not. A control: a release in a gap
   notices nothing.
3. A drag past the slop scrolls the stack under the finger and notices
   `_SCROLL` with the new offset, clamped to the range **by the toolkit** —
   layer 1 still refuses out of range (D11), and the toolkit is a caller that
   never asks for it.
4. A tap without a drag in a scrolled list notices `_CLICK` on the row under
   it, by D13's rule.
5. The repaint rows returned equal what `wsk_rows`/`wsk_area_rows` give for
   the same change, checked against a full redraw byte for byte (§5e's test,
   reused).
6. `wscroll` on `wsk_feed` reproduces `tools/evidence/drag/`'s six checks
   unchanged, and is shorter.
7. The module rules: it links as a module and passes the double link.
8. On the P4: `wscroll` and `wtap` rebuilt, run by a person, timings no worse
   than 2026-11-11's (37.5 ms a frame, 112 rows).

### 8.11 Not decided here

- **The gBASIC backend's home** — in gBASIC beside `qt`, or in whisker. It
  depends on gBASIC's backend interface, which is gBASIC's to say.
- **Proportional text on a desktop.** Named, and pushed to the host (§2.8);
  how a host tells layer 1 how wide a string is will be decided when the
  desktop host needs it.
- **Callbacks.** Possible on top of notices (§8.5) in a host that wants them;
  not proposed.

---

## 9. Directions — what D16 opened, and which hardware each suits

**Written 2026-11-11, from a conversation with Matthew. Proposals, nothing
built**, except where a line says *ratified*. This is a map of what whisker
could be, so that the next iterations are chosen against all of it rather
than one at a time. §8 is the toolkit; this is everything around it.

| direction | C5 (presentation) | P4 (touch) | desktop / browser | whose work |
|---|---|---|---|---|
| nesting (D17) | refused by profile | yes | yes | whisker, layer 1 |
| overflow: wrap (D18) | yes, if affordable | yes | yes | whisker, layer 1 |
| alignment across the axis | yes | yes | yes | whisker, layer 1 |
| fonts as compact outlines | a stroke face | stroke or outline | outline | **RV-9** renderer; whisker measures |
| transitions | no | small regions only | yes | whisker, layer 2 |
| hit by shape, not rectangle | — | yes | yes | whisker, layer 1 |
| unconventional widgets | readouts | yes | yes | whisker |
| on-screen keyboard | no (D6) | **the first real app** | as needed | whisker + an RV-9 module |
| remote client | the C5 served *to* | either end | client | protocol: whisker; transport: RV-9 |
| browser client | — | — | yes | whisker (a page) |
| print | — | — | yes | a print host |

### 9.1 Layout: nesting, overflow, alignment

**Nesting (D17).** A widget may be a stack. Layout recurses; `hit` descends;
`rows` names a nested widget's rows. The ids stay document-unique (D4), so a
nested widget is still addressed by its id, not its path. The C5 profile
refuses a nested tree (`WSK_E_KIND`) and keeps today's flat code. Two
questions to settle by building: whether a stack's children are a pointer to
another array (simplest, and a pointer *passed* is position independent) or
an index into one flat array (cheaper, and closer to how gBASIC's record is
walked); and the stack cost of recursion on `/w0`, which adds to the
rasteriser's (CLAUDE.md, the writer's stack) and must be measured on the P4.

**Overflow (D18): refuse, scroll, wrap.** Wrap breaks a row into lines across
the axis — a column wrapping into columns is the same rule turned. A wrapped
stack's extent across the axis is however many lines it took, which its
parent then refuses, scrolls or wraps. **Text is items**: a text item is one
string, split into words at layout, each word placed by the same rule as a
button and each hit-testable, so a tapped word is free. Breaking a line needs
each word's width, which is §9.2's.

**A fourth answer, proposed: page.** Content that does not fit continues in
the next area — a print host's pages, or columns of a newspaper. Not ratified.

**Alignment across the axis.** Today a narrower widget is always centred
across the stack (`cross_max`). Start, end and stretch are missing, and a
form's labels want start.

### 9.2 Fonts — compact outlines, described once (a request to RV-9)

Today `/w0` draws text by **scaling one 10×20 bitmap** of DejaVu Sans Mono
(`font.c`, 95 × 20 × 5 = **9,500 bytes**): one face, fixed width, soft or
blocky away from its own size. Matthew's proposal, from drawing letters with
a Color Computer 2's `DRAW` strings: **describe each glyph as drawing
instructions, once, and scale them when drawn.**

- **Where the description lives decides the cost.** Outlines inside every
  document are 50–200 bytes a letter and a label would fill `SRC_MAX`. Held
  by the renderer, the document still says `<text>Hello</text>` — a byte a
  letter — and picks a face with `font-family`.
- **Compact in memory, not XML.** Path text is only the authoring form; a
  tool compiles it (as `mkfont.py` compiles today's font). Per glyph: its
  advance, then packed steps — move, line, curve — with each coordinate one
  signed byte on a small grid, scaled at draw. A stroke glyph is ~20–60
  bytes; printable ASCII ~3–5 KB, **less than today's bitmap**, at every size.
- **Two kinds, by hardware.** **Stroke** faces — single lines, the CoCo's
  letters, the public-domain Hershey fonts (1967) — cheap to draw, for the
  C5. **Outline** faces, filled, compiled from TrueType, for the P4 and
  desktop.
- **The same file gives whisker the widths**, so it can lay out proportional
  text and break lines (§9.1). That is whisker's half; the renderer is
  RV-9's, and this goes to the RV-9 session as a request.
- **The browser client** loads the same file once and expands each glyph to
  an SVG `<symbol>`, so every screen draws the same letters.

### 9.3 Transitions

Done by the toolkit, not the renderer: a value moves a step a frame and the
region it touches is repainted. The P4 says what that affords — a 112-row
pane at 37.5 ms is ~27 fps (§5e, on the board), so a button easing or a
panel sliding is fine and a full screen is not. A host too slow for one
**skips to the end state** — the one substitution whisker allows, because a
skipped animation never shows anything false about the program's state.

### 9.4 Unconventional widgets, and the one ability they share

**Built first without shapes, 2026-11-14: `wpiano`** (`src/module_piano.c`),
two octaves on the P4 through its speaker. A piano's black keys overlap its
white ones and whisker's stacks never overlap, so the keyboard is two rows:
the white keys, and above them the black keys with the narrow upper parts of
the white keys between, sized to sit exactly over their lower parts, with a
two-pixel spacer where two white keys meet. Every part a finger can land on
is a rectangle, and it looks like a piano. Matthew, playing it: *"no delay...
very nice sounds."* Getting there taught four things, three of them about any
whisker program on the board:

1. **Every finger is its own.** `/touch` names the finger of every event; the
   first version read them all as one, and two fingers re-struck each other's
   keys — heard as "only one sound channel". The mixing was never the limit.
2. **A tall repaint is a long pause.** Pressing a key repainted it, and a key
   is nearly the screen's height: about 200 ms on the P4 (§5e's 229 ms for
   552 rows), during which no finger was read and no note started. Notes came
   seconds late (27 of 27 over 50 ms, worst 5.7 s). Now a held key lights a
   strip a dozen rows high, and in every pass the sound is struck and written
   **before** anything is drawn. **Draw little, and draw after the thing a
   person is waiting for.**
3. **Time lost is skipped, not owed.** Catching up the sound a long repaint
   had missed filled the codec's 120 ms queue with sound that should already
   have played, and every note after waited behind it.
4. **A stack figure copied is a stack figure wrong.** 8,192 was taken from
   `wkeys`; the light strip's 1,792 bytes of widgets on the stack took the
   program past it, and the board **panicked twice** the moment it started.
   Measured, its own frame is 6,000 and its chain over 11,700 with the
   rasteriser beneath; it declares 16,384. CLAUDE.md said this in October
   ("do not hand a whisker program a stack number from modules/pic") and the
   rule held: measure it.

The run after all four, Matthew playing chords and runs: **46 notes, the
worst 47 ms from the finger's report to its note's first sound being
written, none over 50 ms** — against the run before's 27 of 27 late and
5.7 s at worst. No reboot.

**Hit by shape**: `hit` today tests rectangles. Testing a widget's own path —
a circle, a sector, a room on a plan — is what opens: radial menus (better
than drop-downs under a finger), dials and knobs turned by dragging round,
arc sliders and gauges, a floor plan whose rooms are buttons, a chart you tap
into (gBASIC's `chart.bas` already emits SVG), the P4's camera with each
detected face a widget, a piano keyboard on the P4's speaker. Conventional
widgets come first; these are why SVG was worth choosing.

### 9.5 The on-screen keyboard — the P4's first real app

Most of it is prototyped: `host/linux/input.c` types through a drawn
keyboard, and `tools/evidence/keyboard/` priced it. It is §8.9's second step
(the field and focus) made useful — a P4 that types with no USB keyboard —
and it settles the compact-keyboard decision still open in `roadmap.md` §4.

### 9.6 Served applications — an X11 for appliances

whisker's two halves already have X's shape: the application runs where its
data is, the screen is wherever the client is, and between them go **SVG
documents (or changed bands) one way and points and keys the other**. Unlike
X there is no drawing protocol to standardise — SVG is it. With RV-9 headed
for RISC-V 64, an RV-9 machine serving panels to screens elsewhere is a real
product for *non-office* applications: instruments, control panels, kiosks,
the house. The C5, which has no input, could be operated from anywhere. RV-9
already has `httpd`, peers and `execd`; the protocol is whisker's to write.

### 9.7 The browser client

A browser is a full SVG renderer with mouse, keyboard and touch. A page that
receives whisker's documents and posts events back makes every phone, tablet
and laptop a whisker screen with nothing installed — and answers §8's
desktop question of *what draws the SVG* for free. **Every widget already
carries an `id` (D4)**, so the page can replace the changed elements rather
than the document. **The caution:** a browser draws far more SVG than `/w0`,
so a host must declare what it can draw and whisker must refuse the rest (D8's
rule), or a panel that looks right in the browser breaks on the board.

### 9.8 Print

SVG is vector, so it prints sharp at any resolution, and browsers and
`rsvg-convert` turn it into PDF. A print host sets three things: **units** —
the `viewBox` in millimetres rather than device pixels, a host setting and
not a different layout; **pages** — §9.1's proposed *page* overflow; and a
**print palette**, since a dark background is for screens.

### 9.9 The order this suggests

**Layout before the toolkit**, because the toolkit addresses widgets in
stacks and nesting changes how they are addressed — building §8 on flat
stacks would mean building it twice.

1. **Nesting** (D17), then **wrap** with text as items (D18), then
   cross-axis alignment. Monospace widths are enough to start wrap; the font
   request (§9.2) goes to RV-9 in parallel.
2. **The toolkit, §8** — press, click, drag-scroll — on nested stacks.
3. **The keyboard on the P4** (§9.5).
4. **The browser client** (§9.7) — the first desktop-tier screen.
5. **Hit by shape** and the first unconventional widget (§9.4).
6. Overlays, `table`/`tree`, served applications, print.
