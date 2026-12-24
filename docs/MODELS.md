# Making a character that moves

The plugin moves spare bones that the game's own body already has. In your character's skeleton you **move** them to where the
tail, ears and hair are (don't turn them) and weight the mesh to them. Without the plugin those parts are then simply stiff.

## Tail: six joints, from the hips to the tip

| Joint | Game bone | Tag | Sits under |
| --- | --- | --- | --- |
| 0 | HH_R_WaistFront_Reverse_Root | 48FD | BM_Stomach_R_low |
| 1 | Tuck_L_Tgt | AA0B | BM_Stomach_L_low |
| 2 | Tuck_R_Tgt | A729 | BM_Stomach_R_low |
| 3 | BM_Stomach_WeaponTuck | DFC5 | BM_Stomach_low |
| 4 | PH_DuffleDrop_SM | 400A | SKEL_Spine0 |
| 5 | HH_R_WaistFront_Reverse | 9FD3 | joint 0 |

- The plugin reads the tail's shape from the model. It starts when joint 0 is within 35 cm of SKEL_Pelvis, joint 5 is more than
  70 cm away from it, and each piece is 5 to 60 cm long. With a settings file 15 cm and pieces of 3 cm are enough.
- Fade the weights over about a third of a piece on either side of a joint. The tail's root is weighted to SKEL_Pelvis.
- Leave the holster bones `HH_R_WaistFront_Root`, `HH_R_WaistRear_Root` and `HH_L_WaistRear_Root` where the game has them.
  Gun bones hang under them, and animation can carry a gun out into the tail.
- Hidden in vehicles, the tail shrinks to a point inside the body. Where that is comes from [the settings file](#the-settings-file).

## Ears, mane and hair

| Chain | Joint 0 | Joint 1 |
| --- | --- | --- |
| Left ear | EarJaw_L (BCA3) | EarRig_L_Side (C068) |
| Right ear | EarJaw_R (BCC9) | EarRig_R_Side (1C5B) |
| Mane, back hair | Ponytail_Root (3F59) | BM_Throat2 (1182) |
| Left side | BM_L_Mastoid2 (9EE1) | |
| Right side | BM_R_Mastoid2 (4052) | |
| Front lock (Lucia's place only) | EarRig_L_Top (5766) | EarRig_R_Top (7CE0) |

- Joint 0 goes where the ear or hair leaves the head, slightly inside the surface. It carries the piece up to joint 1; joint 1
  carries the rest up to the tip. At joint 0, fade into SKEL_Head.
- The plugin only moves them when they rest within 1 cm of the places it knows. For your own character those come from
  [the settings file](#the-settings-file).
- Some masks, balaclavas, beanies and motorbike helmets use these bones too. One of those, shown on the character, gets pulled along.

## The settings file

> New in 0.14.0. It passes the tests outside the game, but hasn't been tried in the game yet.

A plain text file with your character's numbers, so you don't have to change the source: `mods\VicePhysics\jason.txt` for the
character in Jason's place, `mods\VicePhysics\lucia.txt` for the one in Lucia's. It is read once, when the game starts.

```
# the numbers are only an example
tail 0 0.12 0.05  0 1.20 -0.30  0.12 0.02
part ear  2 BCA3 C068  0.07 0.02 0.18  0.09 0.03 0.27  0.11 0.05 0.36  20 30
part ear  2 BCC9 1C5B  -0.07 0.02 0.18  -0.09 0.03 0.27  -0.11 0.05 0.36  20 30
part side 1 9EE1  0.09 0.03 0.05  0.12 0.05 -0.15  20 30
```

| Line | What follows |
| --- | --- |
| `tail` | The first joint, the last joint (x y z each, from SKEL_Pelvis), then how far ahead of the first joint and above it the hidden tail goes |
| `part` | `ear`, `mane`, `side` or `lock`, the number of joints (1 or 2), their tags, the place of each joint, the tip (x y z each, from SKEL_Head), then how many degrees it may swing down and to the side |

- All lengths are in metres: x to the character's left, y backwards, z up. They have to fit the model to within 1 cm.
- One `part` line for each ear and each piece of hair, eight at most. A line starting with `#` is a note.
- `ViceHook.log` says what was read: `Jason's own file: a tail, 3 parts of ears and hair`.

"Left" is the character's own left. Tags are the bones' numbers in hexadecimal.
