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
