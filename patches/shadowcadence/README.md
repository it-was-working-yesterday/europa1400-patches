# Shadow cadence experiment

This test patch for German Gold 2.06 lowers the ordinary time-of-day lighting
threshold from ten integer phase units to one. The phase is derived from the
clock and season, so the interval varies. This exercises the full lighting
update, including projectors, ambient light, fog, sky tint and terrain lighting.
The shadow renderer still uses its existing cache tolerances.

Install the patch with loader 1.2.0-rc.1 or later with API 3 support. The patch
ships its own build symbols. Launch through the patch
manager or patch launcher and check the loader log for `shadowcadence` applied
to the game. For a baseline, set `shadowcadence=0` under `[patches]` in
`e1400patch/e1400patch.ini` and restart. Keep the same graphics settings and
other patches in both runs. Compare a fixed city view and a room with a moving
projector at the same time and game speed. Record the displayed time at each
visible jump and compare frame times across the same interval.

The verified API v2 edit site is at VA `0x0052ab23`, offset `+2` for the
comparison operand. The expected hash is generated with `tools/edit_hash.py`.

## Render interpolation experiment (0.2.0)

This version keeps the one-unit lighting threshold from 0.1.0 and adds a
render-time blend for type-8 shadow projectors. For nearby advancing phases,
it blends from the last displayed phase to the new sample over the observed
interval between lighting samples. This is causal and can lag the clock by
roughly one lighting sample. It snaps after a scene change, a clock jump, or a
gap longer than 15 seconds. Scripted light-set applications clear the blend.
The render pass restores the original phase after drawing.

It also reduces the directional shadow-cache tolerance from 0.01 to 0.001
and the point-light tolerance from 1.0 to 0.1. These are experimental values,
chosen to let projected shadows follow the smaller phase changes while
retaining cache reuse. The native silhouette texture sizes are unchanged.

Compare with 0.1.0 using the same fixed city and room cameras, at the same
time and speed. Check shadow edges for smaller or absent jumps, and check
frame times during steady movement. Include a room transition, a pause and
resume, and accelerated time. The finer tolerances can increase the number
of silhouette redraws.
