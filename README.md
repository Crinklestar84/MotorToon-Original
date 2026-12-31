<div align="center">

# Motor Toon Grand Prix 2

**The 1996 PlayStation racer, running natively on Windows and Linux**

No emulator. No BIOS. Just your own copy of the game.

[![Download for Windows](https://img.shields.io/badge/Download-Windows-2563eb?style=for-the-badge)](https://github.com/Crinklestar84/MotorToon-Original/releases/download/v1.0/MotorToonSetup.exe)
[![Download for Linux](https://img.shields.io/badge/Download-Linux-e8590c?style=for-the-badge)](https://github.com/Crinklestar84/MotorToon-Original/releases/download/linux-v1.0/MotorToon-linux.tar.gz)

<img src="docs/images/start.jpg" width="720" alt="The start of a race on the island track, with palm trees and balloons">

</div>

## What it is

The whole game rewritten in C, so it runs directly on your PC. It plays like the original, with a sharper picture if you want one.

- **Everything on the disc:** the main game, plus Grand Prix R, Tank Combat and Submarine-X
- **Up to 4x sharper picture**, or the original one: press F2 to switch
- **Controllers:** plug one in and play. On Linux, steering, gas and brake are analog
- **Old PCs welcome:** the Linux version has been played on an old PC with Intel graphics
- **PlayStation-style saves**, in a standard memory card file

| Original picture | 4x sharper |
|:---:|:---:|
| <img src="docs/images/picture-original.jpg" width="400" alt="A race in the original PlayStation picture"> | <img src="docs/images/picture-4x.jpg" width="400" alt="The same moment, four times sharper"> |

## How to play

You need your own copy of **Motor Toon Grand Prix (USA)**: a `.bin`/`.cue` backup or the original CD. This project doesn't include the game and can't help you find it.

**Windows**
1. Download and run [MotorToonSetup.exe](https://github.com/Crinklestar84/MotorToon-Original/releases/tag/v1.0).
2. Choose your backup, or put the CD in the drive.
3. Play. Windows may warn you about an unknown publisher, because the installer isn't signed.

**Linux**
1. Download and unpack [MotorToon-linux.tar.gz](https://github.com/Crinklestar84/MotorToon-Original/releases/tag/linux-v1.0).
2. Copy your `.bin` and `.cue` files into the folder.
3. Start `MotorToon`. If a library is missing, it tells you what to install.

The CD option has only been tested with a simulated drive, so a `.bin`/`.cue` backup is the safer choice.

## Controls

| Keyboard | PlayStation button |
|---|---|
| Arrows | Directions |
| S / D / A / W | Cross / Circle / Square / Triangle |
| Q, E / 1, 3 | L1, R1 / L2, R2 |
| Enter / Backspace | Start / Select |

| Key | What it does |
|---|---|
| F1 | Choose one of the four games (save first) |
| F2 | Picture sharpness: original, 2x, 3x or 4x |
| F11 | Full screen |
| Tab (hold) | Fast forward |

<details>
<summary><b>Xbox-style controller (Linux version)</b></summary>

<br>

| Controller | In a race |
|---|---|
| Left stick or D-pad | Steering |
| RT | Gas |
| LT | Brake, then reverse once stopped |
| A | Use item |
| B | Reverse |
| X or LB | Look back |
| Y or RB | Change camera |
| Menu | Pause |

In menus, A is OK and B is back. To adjust the steering, open **Options > Controller Settings > Sensitivity** in the game.
Tank Combat and Submarine-X use the ordinary PlayStation buttons.

</details>

On Windows, a controller works as an ordinary PlayStation one.

## Saving

Save from **Options** in the game, as on the PlayStation. There is no autosave. Your saves are in `card1.mcd`, in the game's folder.

## More pictures

| | |
|:---:|:---:|
| <img src="docs/images/waterfall.jpg" width="400" alt="Cars crossing a bridge in front of a waterfall"> | <img src="docs/images/grand-prix-r.jpg" width="400" alt="Grand Prix R, with a formula car"> |
| <img src="docs/images/drivers.jpg" width="400" alt="Choosing a driver"> | <img src="docs/images/plane.jpg" width="400" alt="A plane flying low over the island track"> |

## Problems?

[Open an issue](https://github.com/Crinklestar84/MotorToon-Original/issues) and say what happened and which system you use. `log.txt` in the game's folder often helps; look through it before you post it.

## For developers

The readable C is in `game/`, and the parts for each system are in `platform/` and `src/`.
[Building and testing](docs/developers.md) · [Known differences from the original](docs/differences.md)

## Credits

C version, Windows and Linux versions, installer: **Crinklestar**.

Unofficial fan project, not connected with Sony. The original game, its characters and the pictures of it belong to Sony Computer Entertainment.
SDL3 is included under [its own license](ext/sdl3_32/share/licenses/SDL3/LICENSE.txt).
