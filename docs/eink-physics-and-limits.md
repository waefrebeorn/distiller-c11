# How e-ink actually works + why naive partial-update rendering is wonky (2026-08-11)

Research synthesis (15+ authoritative sources: Adafruit, Wikipedia, zephray.me
waveform reverse-engineering, Pervasive Displays, NXP, Stack Exchange).

## The physics (what's really happening)
- An e-ink pixel is a capsule of charged pigment particles (black + white) in
  fluid. A voltage applied across the electrodes physically moves the
  particles. **No voltage = bistable (stays put).** Power only moves particles.
- **Waveform = a 4-D LUT** (zephray.me): output depends on (previous
  grayscale, target grayscale, frame number in the sequence, temperature).
  It's NOT "set pixel to value X". It's "drive particles from their CURRENT
  position to the target" over a sequence of voltage frames.
- **Partial refresh reuses the previous pixel state as the start.** If the
  particles didn't fully arrive last time (under-driven), the next partial
  starts from the WRONG position → ghosting, drift, and wonky gray.
- **Flash/full refresh = drive every pixel through a forced sequence
  (black→white→target)** to force ALL particles to a known position before
  the new image. This is WHY e-readers flash — it's not cosmetic, it resets
  the particle state so the waveform has a valid starting point.

## The hard limitations (why "wonky graphics that are not visible")
1. **Only 4 true gray levels (2-bit)** on this UC8253 panel — the waveform
   LUT supports ~4 levels (Black, Dark, Light, White), NOT 256. Sending 8-bit
   grayscale directly does nothing useful.
2. **Gray levels are inaccurate & temperature-dependent.** Mid-grays are the
   hardest (particles stop partway). A "50% gray" rendered twice can land
   differently. **Mid-gray = unreliable; black & white = reliable.**
3. **Partial refresh CANNOT reliably create mid-gray** — it starts from the
   previous position which is often wrong → visible banding/ghosting.
4. **Contrast is low** (~10:1) and reflective (needs ambient light). Fine
   dithering patterns at high resolution are invisible or moiré.
5. **Dithering is a 1:1 mapping onto the 4 real levels, done LAST, at native
   res** — Adafruit: remap to the panel's actual palette (e-ink-4gray.png),
   diffusion-amount ~85% (NOT 100%), tuned per image. Over-diffusion =
   "snowy"; under = "too contrasty".

## Why my approach made wonky graphics
- I was driving the panel with 1-bit MSB packs and my own FS dither as if it
  were a normal display, plus doing region/white partial updates that assume
  pixel state is arbitrary. On real e-ink:
  - **Partial updates that move pixels to mid-gray = ghosting** (the very
    symptom now: full-screen ghosting after my white-refresh + partial mix).
  - **Repeated partials without a full reset accumulate drift** — each one
    starts from a slightly-wrong state.
  - **Region white-clear between partials** causes "wonky" because the pixels
    are being driven from unpredictable states.
- The correct mental model: **every real update should be EITHER a clean full
  refresh (black→white→target, reliable, ~460ms) OR a small partial where the
  changed pixels only flip between KNOWN-good states (black↔white), never
  mid-gray.**

## The correct rendering strategy for this panel (what to build)
1. **Snap grayscale to the 4 real levels first** (not 256 → FS to 1-bit).
   Palette = {Black, DarkGray, LightGray, White}.
2. **Dither ONLY to place the 4-level pattern at native 240x416, last.**
3. **Menu/UI: use black+white + full refresh**, not fine mid-gray partials.
   Full refresh every page/navigation (460ms is acceptable for a menu move;
   it's under the 5s attention span).
4. **Clock/widget ticks: partial ONLY within a known clean region, flipping
   black↔white digits** — never accumulate; do a full refresh when the region
   itself would change or on a fixed cadence.
5. **Don't region-white-clear between partials** on this controller (it drives
   pixels from unknown states). A full refresh IS the clean reset.

## Sources
- Adafruit "Preparing Graphics for E-Ink Displays" — remap to panel palette,
  diffusion-amount 85%, dither last at native res.
- zephray.me "32 level grayscale on E-ink" — waveform is a 4-D LUT, depends
  on previous state + frame + temperature; line-time control for gray.
- Wikipedia Electronic paper — bistability, reflective, flash to prevent
  ghosting.
- Stack Exchange "Why does flashing prevent ghosting" — flash resets particle
  position to a known state before drawing.
- Pervasive Displays / NXP — global vs partial, mid-gray unreliability.
