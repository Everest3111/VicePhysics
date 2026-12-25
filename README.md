<h1 align="center">VicePhysics</h1>
<p align="center"><b>Real-time dynamic physics, eye simulation and experimental facial expressions for <a href="https://github.com/FrosttysBots/VicePeds">VicePeds</a> characters.</b><br>With a clear first-person view, parts that stick out hidden in vehicles, and consumables (food, drinks etc.) that properly reach the mouth.</p>
<p align="center">
  <a href="#will-it-work-with-my-character">Will it work?</a> ·
  <a href="#install">Install</a> ·
  <a href="#using-it">Using it</a> ·
  <a href="#settings">Settings</a> ·
  <a href="#what-the-log-is-for">The log</a> ·
  <a href="#troubleshooting">Troubleshooting</a> ·
  <a href="KNOWN-ISSUES.md">Known issues</a> ·
  <a href="docs/MODELS.md">Making a character</a> ·
  <a href="#build">Build</a>
</p>

<p align="center">
  <a href="https://github.com/Everest3111/VicePhysics/releases/tag/v0.14.0"><img src="https://img.shields.io/badge/release-v0.14.0-2ea44f" alt="Release: v0.14.0"></a>
  <a href="https://github.com/Everest3111/VicePhysics/releases/tag/v0.15.0-rc5"><img src="https://img.shields.io/badge/pre--release-v0.15.0--rc5-orange" alt="Pre-release: v0.15.0-rc5"></a>
</p>

<p align="center"><img src="docs/preview.gif" width="640" alt="Two furry characters standing on a street at night, their tails, ears and hair moving"></p>

VicePeds puts your character into the game. VicePhysics makes the rest of them move.

The game only knows how to animate people, so a tail or long ears stay stiff as a board, the eyes stare straight ahead, a muzzle blocks
the view in first person, and a burger stops short of the mouth. This plugin takes care of all of it, live while you play, with sliders to make it yours.

> Downloads are under [Releases](https://github.com/Everest3111/VicePhysics/releases).
> This page describes the pre-release. The moving eyes, the facial expressions and what belongs to them aren't in 0.14.0, and some defaults were different there.
> VicePhysics is its own project. It isn't part of VicePeds or made by its authors.

> **Coming from 0.15.0-rc4? Please update.** That version can crash the game while its log is on, and all versions before 0.15.0-rc5 moved the
> tail the wrong way in turns and runs. Both are fixed. What still needs testing is in [Known issues](KNOWN-ISSUES.md).

> **Made for furry avatars,** and tested with one in Jason's and one in Lucia's place.
> **Bring your own character (BYOC) is experimental:** others can work, but need some preparation first. See
> [Will it work with my character?](#will-it-work-with-my-character)

> **Facial expressions are experimental and still being worked on.** So far they only work on the two characters this was made with. See
> [Facial expressions](#facial-expressions-experimental)

> **Story mode only,** with your own copy of the game. There are no game files and no character models here.

## What it does

**Physics**

| Part | How it moves |
| --- | --- |
| **Tail** | Lags behind and drifts when you turn, trails when you run, floats when you swim, and goes limp with you in a ragdoll |
| **Ears** | Bob with your steps, blow back at speed, and flick by themselves now and then |
| **Mane and hair** | Swing as you move, and stream back on bikes and boats |
| **Wings** (new) | Sway when you walk, lie back in a run, open in a long fall. Hidden in closed vehicles, or switched off |

**Eye simulation** (new in the pre-release, for characters with [eye bones](docs/MODELS.md#eyes-up-to-five-bones))

| Part | What it does |
| --- | --- |
| **Blinking** | The eyes blink when the game has the original character blink, and by themselves when it doesn't |
| **Looking around** | The pupils jump from place to place and look into your turns, and the eyelids go along with them |
| **Closing** | The eyes shut when the game shuts the original's, for example asleep. With **Close Eyes When Down** on they also shut when you are knocked down or lie still |
| **Following the game** | The eyes turn to where the game wants your character to look, for example at somebody they talk to |

<h4 id="facial-expressions-experimental">Facial expressions (experimental, still being worked on)</h4>

The face takes on the mood the game gives the original character: the expressions you pick for a selfie, and moods in scenes and fights.

| | |
| --- | --- |
| **Works** | Happy, smug and angry faces, seen in the game with the selfie expressions |
| **Hardly tested** | Sad, surprised and hurt faces, closing one eye alone for a wink, and moods in cutscenes |
| **Not there yet** | Talking: the mouth doesn't move with the words. Some faces look a bit odd, mostly around the mouth |
| **Needs** | A character with face bones. Only the two characters this was made with have them, and there is no guide for adding them to yours yet |

Don't like it? Switch **Expressions** off, or turn **Strength** down.

**Fixes for characters that aren't shaped like people**

| Fix | What it does |
| --- | --- |
| **First person** | Your own head is hidden, so no muzzle or mane blocks the view |
| **Vehicles** | In cars, planes and helicopters the tail tucks away and the ears and hair lie flat. On boats and bikes the tail stays out, unless you choose to hide it there too |
| **Eating and drinking** | The hand goes all the way to your character's mouth, not to where a person's would be |
| **Phone** | On foot the view goes to first person while you look at the phone, and back when you put it away. Calls, scanning with the phone's camera and gadgets like the key cloner keep your normal view |

**Clothes and wings to switch** (new, for a character in Lucia's place whose model was made for them)

| Switch | What it does |
| --- | --- |
| **Lucia's Clothes** | Changes between two outfits while you play. Both are in the model, each on spare bones of its own. The one worn follows the body, the other is shrunk to almost nothing inside the chest, so nothing has to load |
| **Lucia's Wings** | Wings on or off. They hang on six spare bones, three on each side |

On other characters these switches do nothing. There is no guide yet for making such a model.

All of it can be switched off or tuned in the game: see [Settings](#settings).

Tails, ears, hair and eyes also move on the other lead when they stand by, and in cutscenes.

## Will it work with my character?

So far only two furry avatars have been tested. Bringing your own character is **experimental**: expect to edit the model and to write a small settings file for it. If you try one, open an issue and tell how it went.

**A character straight from the VicePeds importer won't get a moving tail or ears by itself.** The model has to be prepared first:

| Your character | What you get |
| --- | --- |
| In **Jason's or Lucia's place**, with the tail joints from [docs/MODELS.md](docs/MODELS.md) | A moving tail. Its shape is read from the model |
| The same, with ear and hair joints **and a [settings file](docs/MODELS.md#the-settings-file)** with its numbers | Moving ears and hair too. The file hasn't been tried in the game yet |
| The same, with eye bones and their lines in the settings file | Moving eyes and blinking too. New in 0.15.0; for other characters not tried in the game yet |
| Your own character's **facial expressions** | Not yet. Everything else works without them |
| In Jason's or Lucia's place, without those joints | No movement. The hidden head, the phone view and the hands don't need them |
| Added as a **new person** with VicePeds | Not tried. People standing around are never moved |

Without a settings file the plugin uses the ear, hair and eye numbers of the two characters it was tested with, and their spot for a hidden
tail.

## What you need

| Needed | Details |
| --- | --- |
| The game | The Xbox Series version, build **1.0.2.1**. With any other version the plugin does nothing |
| [ViceHook](https://github.com/0x000NULL/vicehook) | Loads the plugin. Built with the SDK of **0.29.2**, last played with **0.33.0** |
| [VicePeds](https://github.com/FrosttysBots/VicePeds) | Puts your character into the game |
| [Kerosene](https://github.com/ACDevkit/Kerosene) | Optional, for the settings menu. Last played with 0.15.0 |

## Install

1. Get your character into the game with VicePeds first, in Jason's or Lucia's place, and check that it shows up.
2. **Close the game.**
3. Download the zip from [Releases](https://github.com/Everest3111/VicePhysics/releases) and unzip it, or [build](#build) `VicePhysics.asi` yourself.
4. Copy `VicePhysics.asi` into the `mods` folder, next to `ViceHook.dll`. It is the folder VicePeds is in too.
5. Start the game and load your save.

```
mods\
├── ViceHook.dll
├── VicePeds.asi
├── Kerosene.asi          optional
└── VicePhysics.asi       this plugin
```

**To check it,** open `ViceHook.log` in the same folder and look for these lines:

```
[VicePhysics] 0.15.0-rc5 ready: ...
[VicePhysics] tail found: ...
[VicePhysics] ears and hair found: ...
[VicePhysics] eyes found
```

**Update:** close the game and copy the new file over the old one. Settings in Kerosene stay.
**Remove:** close the game and delete `VicePhysics.asi`. It changes no game files and no save.

## Using it

There is nothing to switch on, and VicePhysics has no keys of its own. Load in and move: walk, turn quickly, swim, take a boat.

To change something, open Kerosene (its menu key is in its own README) and go to **Addons > VicePhysics**. Changes count at once, so you can stand in
the street and try. They are kept for next time, every description ends with the default, and every page with numbers has **Reset to Normal**.

**Some starting points**

| You want | Change |
| --- | --- |
| A firmer, livelier tail | Stiffness up |
| A soft, heavy tail | Stiffness down |
| A tail that stops sooner | Settle Speed up |
| Less drifting after a quick turn | Turn Looseness down |
| Hair or ears that bob less when walking | Hair Bounce or Ear Bounce down |
| Ears that stand still | Ear Movement and Ear Flicks to 0 |
| Eyes that always look about by themselves | Eyes Follow the Game off |
| Stronger or weaker expressions | The page Jason's Face or Lucia's Face: Strength |
| Calmer eyes | Look Changes and Blinking down |
| Consumables (food, drinks etc.) that stop short of the mouth, or go into the face | Eating and Drinking: Further Forward, Further Up |

## Settings

**VicePhysics**

| Setting | Default | What it does |
| --- | --- | --- |
| Tail Movement | on | Off: the tails stay stiff |
| Lucia's Clothes | Christmas | Which of the model's two outfits Lucia wears: Christmas or Goth Set. For a model that brings both |
| Lucia's Wings | on | Off: the wings are gone. For a model with wings |
| Lucia's Wing Movement | 100 % | 0–200 %. How much the wings swing and flap. 0: stiff |
| Floaty Motion | off | On: the air holds tail, ears and hair back. They stream behind in a run, rise in a fall and glide back. Off: springier |
| Hide Head in First Person | on | Off: your own head can block the view |
| Hide Tail in Vehicles | on | In cars, planes and helicopters |
| Hide Tail on Boats | off | On boats and jet skis |
| Hide Tail on Bikes | off | On motorbikes and quads. Some bicycles aren't recognised yet |
| Stay Clean | on | Dirt and blood on the character you play go away by themselves, every two seconds |
| First Person with the Phone | on | On foot, while you look at the phone. In a call, during a scan with the phone's camera and with gadgets the view stays as it is |
| Fold Ears in Vehicles | on | Under a roof the ears lie back and the hair lies flat |
| Close Eyes When Down | off | When you are knocked down, or after about four seconds of lying still |
| Eyes Follow the Game | on | The eyes turn to where the game wants your character to look, as far as the sliders allow. Off: they always look about by themselves |
| Blinks Follow the Game | on | The eyelids close when the game closes the original's. Off, or when the game does nothing: they blink by themselves |
| Expressions | on | Experimental. The face shows moods. Needs a character with face bones |
| Write the Log | on | Notes what the plugin does, to find problems: see [What the log is for](#what-the-log-is-for). Off: only errors are written, and nothing is measured |

**Jason's Tail, Lucia's Tail**

| Setting | Range | Default | What it does |
| --- | --- | --- | --- |
| Stiffness | 50–200 % | 100 | How strongly it is pulled back to its shape |
| Side Swing | 50–200 % | 150 | How loosely it swings left and right when you turn |
| Settle Speed | 60–250 % | 120 | How soon it stops swinging |
| Idle Sway | 0–300 % | 100 | How much it sways by itself on land |
| Walking Sway | 0–100 % | 25 | How much of the hips' swaying is passed on |
| Maximum Bend | 15–60° | 60 | How far each joint may bend |
| Swimming Looseness | 50–200 % | 100 | How loose it is and how wide it sweeps in water |
| Turn Looseness | 0–200 % | 100 | How far it is left behind and drifts after a quick turn, and with Floaty Motion also when you run |
| Tail in the Wind | 0–300 % | 100 | How much the wind of a ride lifts it, on bikes and boats |

**Jason's Ears and Mane, Lucia's Ears and Hair**

| Setting | Range | Default | What it does |
| --- | --- | --- | --- |
| Ear Movement | 0–200 % | 100 | How loose the ears are. 0: they stand still |
| Ear Stiffness | 50–200 % | 150 | How strongly they are pulled back upright |
| Ear Settle Speed | 50–250 % | 100 | How soon they stop swinging |
| Ear Maximum Bend | 30–150 % | 100 | How far they may swing out |
| Ears in the Wind | 0–300 % | 100 | How much they blow back at speed |
| Ear Bounce | 0–200 % | 100 | How much they bob with every step |
| Ear Flicks | 0–300 % | 0 | How often an ear flicks by itself. 0: never |
| Hair / Mane Stiffness | 50–200 % | 100 | How strongly it is pulled back to its shape |
| Hair / Mane Movement | 0–200 % | 100 | How loose it is. 0: it stays still |
| Front Hair Movement | 0–200 % | 100 | The same for the front hair alone. Lucia only |
| Hair / Mane Settle Speed | 50–250 % | 100 | How soon it stops swinging |
| Hair / Mane Maximum Bend | 30–100 % | 100 | How far it may swing out |
| Hair / Mane in the Wind | 0–300 % | 100 | How much it blows back at speed |
| Hair / Mane Bounce | 0–200 % | Jason 50, Lucia 30 | How much it bobs with every step |

**Jason's Eyes, Lucia's Eyes**

| Setting | Range | Default | What it does |
| --- | --- | --- | --- |
| Try It Out | Off, Left, Right, Up, Down, Closed | Off | Holds the eyes there while you set the values below. Not kept for next time |
| Blinking | 0–300 % | 100 | How often they blink. 0: never |
| Blink Speed | 30–200 % | 100 | How fast the lids close and open |
| Look Sideways | 0–35° | 18 | How far the pupils turn left and right at most |
| Look Up and Down | 0–25° | 12 | How far they turn up and down at most |
| Look Speed | 10–300 % | 100 | How fast they jump from one place to the next |
| Look Changes | 0–300 % | 100 | How often they look somewhere else. 0: straight ahead |
| Look into Turns | 0–200 % | 100 | How much they look to the side you turn to |
| Eyelids Follow | 0–150 % | 60 | How much the lids go along with the pupils |
| Sleepy Eyes | 0–80 % | 0 | How far the lids hang down |

**Jason's Face, Lucia's Face** (experimental)

| Setting | Range | Default | What it does |
| --- | --- | --- | --- |
| Mood | Automatic, Neutral, Happy, Smug, Angry, Sad, Surprised, Hurt | Automatic | Automatic: what the game shows on the original's face, and what goes on, such as a hit or a fall. Any other stays |
| Strength | 0–130 % | 100 | How strong the expressions are. 0: none |
| Change Speed | 20–300 % | 100 | How fast the face goes from one to the next |

**Eating and Drinking**

| Setting | Range | Default | What it does |
| --- | --- | --- | --- |
| Hands Reach the Mouth | on / off | on | Off: the hand stops where a person's mouth would be |
| Further Forward | 0–12 cm | 7 | How far the hand goes on, away from the face |
| Further Up | 0–8 cm | 1 | How far it goes up |

The two distances count for both leads. Without Kerosene the defaults are used.

## Good to know

- **Problems, limits and what still needs testing** are listed in [KNOWN-ISSUES.md](KNOWN-ISSUES.md), with what you can do about them.
- **Other mods:** used together with VicePeds, Kerosene and VI-Emotes. The order they load in doesn't matter.

## What the log is for

VicePhysics keeps a plain text log, so a problem can be found when something looks wrong. **It stays on your PC and nothing is sent anywhere:**
the plugin has no code to go online.

| | |
| --- | --- |
| **Where** | In `ViceHook.log` in the `mods` folder, on lines with `[VicePhysics]`. Open it with any text editor |
| **What it notes** | Only the game: which moving parts your character has, how far they swing, where the eyes look, which mood the face shows, when the view, the phone or a vehicle changes something, your VicePhysics settings, and how much time the plugin takes |
| **What it doesn't** | No key presses, no screenshots, no names, accounts or passwords, and nothing from other programs |
| **Switch it off** | **Addons > VicePhysics > Write the Log**. Then only errors are written |

ViceHook and the other plugins write to the same file, and their lines can hold more, such as folder names. So look through it before you share it.

## Troubleshooting

Everything the plugin does is in `ViceHook.log`, on lines with `[VicePhysics]`.

| You see | What it means |
| --- | --- |
| The game freezes and closes | With 0.15.0-rc4 the log can cause it: update to 0.15.0-rc5. With a newer one please report it, with the time |
| No `[VicePhysics]` lines at all | The file isn't in the folder ViceHook loads from, or ViceHook itself isn't running |
| `off: this is not game build 1.0.2.1` | Another game version. It needs an update of the plugin |
| `off: the game's code for ... is not what 1.0.2.1 has` | Another mod has changed the same place in the game. Try without it |
| `off: a fault in the pose work` | Something went wrong and the plugin stopped itself. Please report it |
| `no tail on this character` | The model's tail joints aren't where they should be: [docs/MODELS.md](docs/MODELS.md) |
| `no moving ears or hair on this model` | Its ear and hair joints don't match its numbers: [the settings file](docs/MODELS.md#the-settings-file) |
| `no moving eyes on this model` | The model has no eye bones, or they don't match its numbers. Everything else works without them |
| The face never changes | The character has no face bones, or **Expressions** is off. Blinking and looking work without them |
| `some lines make no sense and were left out` | A line in the character's settings file is wrong |
| The view stays in first person after the phone | Switch **First Person with the Phone** off and on again, and please report it with the time |
| No VicePhysics page in Kerosene | Check that the addon isn't switched off in Kerosene's addon settings |

**Reporting a problem:** look at the [known issues](KNOWN-ISSUES.md) first. If it isn't there, open an issue with your game, ViceHook and Kerosene versions, what you were doing, and the
`[VicePhysics]` lines from the log. Look through them first and leave out anything private. Don't attach game files.

## Build

You need Visual Studio 2022 with **Desktop development with C++**, CMake 3.21 or newer, and Git.

```
git clone https://github.com/Everest3111/VicePhysics
git clone --branch v0.29.2 https://github.com/0x000NULL/vicehook
cd VicePhysics
cmake -S . -B build -A x64 -DVICEHOOK_SDK=../vicehook/template/SDK
cmake --build build --config Release
```

The result is `build/Release/VicePhysics.asi`.

## How it works

The plugin hooks one place, five bytes right after the game has posed a skeleton, so other mods that hook the pose function
itself (VI-Emotes, ViceHook, Kerosene) have already run. There it moves the joints and writes their places back. It checks the
game's version and code first and stays out if anything differs. Nothing is written to disk except log lines.

| File | What it is |
| --- | --- |
| `src/main.cpp` | The hook, finding the characters, vehicles, first person, the settings page |
| `src/tail.h` | The tail's springs |
| `src/hair.h`, `src/hairshape.h` | The ears' and hair's springs, and where they are on each model |
| `src/wardrobe.h`, `src/wardrobedata.h` | The wings' springs and the outfits, and which bones they hang on |
| `src/character.h` | Reading a character's own settings file |
| `src/eyes.h` | Blinking and looking around |
| `src/mood.h`, `src/moodtable.h` | The expressions, and how far each face bone goes for them on the two tested characters |
| `src/gamemood.h`, `src/face.h`, `src/clip.h` | Reading the game's own mood, look and eyelids |
| `src/arm.h` | Taking the hand to the mouth |

**Planned:** finished facial expressions with a guide for your own character, an easier way to prepare one, a guide for wings and outfits, and simple
collision for the tail.

## Credits and licence

MIT, see [LICENSE](LICENSE). Made to go with [VicePeds](https://github.com/FrosttysBots/VicePeds). Built on
[ViceHook](https://github.com/0x000NULL/vicehook) by Ethan Aldrich and the
[Kerosene](https://github.com/ACDevkit/Kerosene) addon API; see [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md).

VicePhysics is built with the help of AI tools and tested in the game by its author.

No characters are included. Before you use somebody's avatar, check that its creator's terms allow it.

Not affiliated with Rockstar Games, Take-Two Interactive, or any of the projects above.
