# Equipment worker cleanup

When a robber, thief, or guardsman leaves while **Equip** is open, the game
removes the worker and portrait but tries to free the weapon window as a
control. A weapon can remain visible, the row can stay empty, and a HUD control
with the same numeric ID can be freed by mistake.

The patch checks the live roster before the game refreshes the window. From
the first gap or departed worker onward, it frees the weapon controls,
portrait, background and child window, and clears each row's cached handles.
The game's normal refresh fills the first free rows so remaining workers move
up. Workers above the gap keep their existing controls.

The patch ships its own build symbols and requires loader API 3.

## Verification

The Equip Fix regression covers an unchanged roster, two departures with a
survivor between them, cleanup of weapon controls and child windows, and a
worker returning to a cleared row.

On German Gold 2.06, send an equipped worker outside while the Equip window
is open. The weapon should disappear and the workers below should move up.
Then send two workers out, keep the window open until one returns, and check
that their recreated weapons are selectable and the HUD remains intact.
