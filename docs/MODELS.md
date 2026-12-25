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

### Six more joints for a smoother tail

New in 0.15.0-rc5 and hardly tested. For a long, strongly curved tail you can put one more joint into the middle of each piece. They are optional,
but it takes all six:

| In the middle of the piece after joint | Game bone | Tag |
| --- | --- | --- |
| 0 | BM_L_NeckBack0 | E28A |
| 1 | BM_L_Top_Breast | E300 |
| 2 | BM_R_Top_Breast | CB11 |
| 3 | PH_L_Breast | FDDA |
| 4 | PH_R_Breast | FD3A |
| 5 (up to the tip) | BM_pelvisRearLo | D543 |

- Each has to rest within 45 % of its piece's length from the middle. `ViceHook.log` then says `six more bones in between`.
- Four of these bones also carry the wings of the tested character, so a model can have one or the other.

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

## Eyes: up to five bones

The game can't use your avatar's blend shapes, so eyes and lids hang on spare bones of the head too. Every one of them is optional: with
only the two eyeballs the eyes look around but don't blink.

| Bone | What hangs on it | What it does | Used for the tested characters |
| --- | --- | --- | --- |
| Left eyeball, right eyeball | Each eyeball, fully | **Turns** about its own place, so put it at the point the eye turns about | FB_Teeth_L_Incisor01_Top (EC39), FB_Teeth_R_Incisor01_Top (77AA) |
| Lids down | What moves down when the eyes shut | Slides | FB_Teeth_L_Canine01_Top (F3C2) |
| Lids up | What moves up when the eyes shut | Slides | FB_Teeth_R_Canine01_Top (EA62) |
| Lids along | The lids around the pupils | Slides a little with the look | FB_Teeth_L_Incisor11_Top (04BA) |

- One bone for the lids serves both eyes. It can stand anywhere, for example between them: it only slides.
- Take the weights from your avatar's own "eyes closed" shape: a point that moves half as far as the furthest one gets half the
  weight. The rest stays on SKEL_Head.
- A point's weights can't add up to more than 1. If the same points follow two bones, make the weights smaller and let the bones go
  further.
- These are the game's upper teeth. That works because your character doesn't show the game's own teeth.

## Facial expressions: not for your own character yet

Expressions are experimental and still being worked on. They hang on more spare bones of the head and need a table of how far each one goes
for every mood. That table exists only for the two characters this was made with, inside the plugin, so for any other character the face stays
as it is. A guide and lines for the settings file will come when they are finished. Eyes and blinking don't need any of this.

## The settings file

> It passes the tests outside the game, but hasn't been tried in the game yet. The lines for the eyes are new in 0.15.0.

A plain text file with your character's numbers, so you don't have to change the source: `mods\VicePhysics\jason.txt` for the
character in Jason's place, `mods\VicePhysics\lucia.txt` for the one in Lucia's. It is read once, when the game starts.

```
# the numbers are only an example
tail 0 0.12 0.05  0 1.20 -0.30  0.12 0.02
part ear  2 BCA3 C068  0.07 0.02 0.18  0.09 0.03 0.27  0.11 0.05 0.36  20 30
part ear  2 BCC9 1C5B  -0.07 0.02 0.18  -0.09 0.03 0.27  -0.11 0.05 0.36  20 30
part side 1 9EE1  0.09 0.03 0.05  0.12 0.05 -0.15  20 30
eye left  EC39  0.035 -0.07 0.10
eye right 77AA  -0.035 -0.07 0.10
lids down  F3C2  0 -0.10 0.10  0 0.004 -0.040
lids up    EA62  0 -0.10 0.10  0 -0.010 0.042
lids along 04BA  0 -0.10 0.10  0.016 0 0  -0.016 0 0  0 0 0.022  0 0 -0.028
```

| Line | What follows |
| --- | --- |
| `tail` | The first joint, the last joint (x y z each, from SKEL_Pelvis), then how far ahead of the first joint and above it the hidden tail goes |
| `part` | `ear`, `mane`, `side` or `lock`, the number of joints (1 or 2), their tags, the place of each joint, the tip (x y z each, from SKEL_Head), then how many degrees it may swing down and to the side |
| `eye` | `left` or `right`, the bone's tag, its place (x y z, from SKEL_Head) |
| `lids` | `down` or `up`, the tag, the place, then how far the bone goes to shut the eyes (x y z) |
| `lids along` | The tag, the place, then how far the bone goes when the eyes look left, right, up and down (x y z each) |

- All lengths are in metres: x to the character's left, y backwards, z up. They have to fit the model to within 1 cm.
- One `part` line for each ear and each piece of hair, eight at most. Leave out any `eye` or `lids` line you have no bone for. A line starting with `#` is a note.
- `ViceHook.log` says what was read: `Jason's own file: a tail, 3 parts of ears and hair, eyes`.

"Left" is the character's own left. Tags are the bones' numbers in hexadecimal.
