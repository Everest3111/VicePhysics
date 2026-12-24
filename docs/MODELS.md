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
  70 cm away from it, and each piece is 5 to 60 cm long.
- Fade the weights over about a third of a piece on either side of a joint. The tail's root is weighted to SKEL_Pelvis.
- Leave the holster bones `HH_R_WaistFront_Root`, `HH_R_WaistRear_Root` and `HH_L_WaistRear_Root` where the game has them.
  Gun bones hang under them, and animation can carry a gun out into the tail.
- Hidden in vehicles, the tail shrinks to a point inside the body: `kInside` in `src/main.cpp`.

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
- The plugin only moves them when they rest within 1 cm of the places in `src/hairshape.h`. For your own character, put in its
  numbers there: each joint and tip in metres from SKEL_Head (x sideways, y backwards, z up), and how far the chain may swing
  down and sideways before it goes into the body. Then build the plugin again.
- Some masks, balaclavas, beanies and motorbike helmets use these bones too. One of those, shown on the character, gets pulled along.

"Left" is the character's own left. Tags are the bones' numbers in hexadecimal.
