![Romeo Is a Dead Man Ultrawide Fix](assets/cover.jpg)

# Romeo Is a Dead Man Ultrawide Fix

**English** | [Português](README.pt-BR.md)

Makes *Romeo Is a Dead Man* fill 21:9 and 32:9 screens, with the HUD and menus in their correct proportions.

## ⬇️ [Download RomeoUltrawide.zip](https://github.com/Vevo999/Romeo-Is-a-Dead-Man-Ultrawide-Fix/raw/main/download/RomeoUltrawide.zip)

For the Steam version on Windows, game version **1.5.1**. Install it in [4 steps](#install).

> **Status:** the fix runs in the real game at 3440x1440 (21:9). Menus, cutscenes and the HUD were checked there. 32:9 and a full playthrough are untested. If something looks wrong, please [open an issue](https://github.com/Vevo999/Romeo-Is-a-Dead-Man-Ultrawide-Fix/issues).

## What it fixes

| | Original game | With the fix |
| --- | --- | --- |
| **Gameplay picture** | Black bars at the sides | Fills the whole screen |
| **Field of view** | Can crop the top and bottom when the bars are removed | Keeps the full height and shows more at the sides |
| **Real-time cutscenes** | Black bars | Fill the screen without stretching, including right after a camera cut |
| **Video cutscenes** | 16:9 | Shown whole, with nothing cropped or stretched. The sides are black |
| **HUD** | Stretched and out of place without the bars | Health, weapons and notices go to the real edges of the screen, at their original size |
| **Damage numbers and markers** | Drift away from the enemy | Stay where the game places them, in the 16:9 area |
| **Menus** | Stretched | Keep their proportions, and full-screen backgrounds are zoomed to reach the edges |
| **Fades and cinema bars** | Cover only the middle of the screen | Cover the whole screen |
| **Pause menu, cutscene pause and options** | Background stops before the edges | Background reaches the edges |
| **2D ship sections** | Made only for 16:9 | Stay in 16:9 on purpose, because the scenery ends there |

### What is new in this version

- **HUD at the real screen edges.** Health, weapons and notices use the whole width of the screen.
- **Menu backgrounds reach the edges**, without stretching.
- **Video cutscenes are shown whole**, with clean black sides and nothing cropped.
- **No black bars at camera cuts** in real-time cutscenes.
- **Works on game version 1.5.1.** The earlier fix it builds on only worked on 1.4.2.
- **Finds the game's code by itself.** It has no fixed addresses, so small game updates may not break it. If an update changes too much, the fix turns itself off and the game runs as normal.
- **Field of view is applied to every camera.** Before, cameras that used the game's default setting were skipped.
- **Lighter.** It no longer goes through every game object on every frame, and it only changes what needs changing.
- **Fixed a memory leak** that grew while menus and the HUD were on screen.
- **Does nothing on 16:9 screens.**
- **Settings file and log**, to turn parts off and to find problems.

## Install

1. **Remove older ultrawide fixes.** See [the list below](#remove-older-fixes-first).
2. **Open the game folder.** In Steam, right-click the game and choose **Manage > Browse local files**.
3. **Extract `RomeoUltrawide.zip` there.** Accept merging the `SevGame` folder, and replacing `winmm.dll` if Windows asks.
4. **Start the game** and choose your monitor's resolution in the options.

The folder should look like this:

```
ROMEO IS A DEAD MAN\SevGame\Binaries\Win64\
  SevGame-Win64-Shipping.exe    the game, unchanged
  RomeoUltrawide.asi            the fix
  RomeoUltrawide.ini            settings
  winmm.dll                     loads the fix
```

**Did it work?** After starting the game, open `RomeoUltrawide.log` in that folder. It should contain `Ready. The fix is active.`

### Remove older fixes first

Two fixes at once get in each other's way. In `SevGame\Binaries\Win64`, delete these if you have them:

- `SUWSF.asi` and `SUWSF.ini`
- `RIADMW_SomeUIFixes.asi`

### Linux and Steam Deck

Not tested. Add this to the game's launch options so the fix can load:

```
WINEDLLOVERRIDES="winmm=n,b" %command%
```

## Settings

Edit `RomeoUltrawide.ini` and restart the game.

| Setting | What it does |
| --- | --- |
| `[General] Enabled` | `0` turns the whole fix off |
| `[Camera] Enabled` | `0` leaves the picture as in the original game |
| `[Interface] Enabled` | `0` leaves the HUD and menus as in the original game |
| `[Interface] FullWidth` | Screens that must cover the whole monitor |
| `[Interface] Ignore` | Screens the fix must not touch |
| `[Interface] Backgrounds` | `0` leaves menu backgrounds in 16:9 |
| `[Interface] BackgroundNames` | Words that identify a background picture by its name |
| `[HUD] Edges` | How far the HUD goes to the screen edges: `100` all the way, `50` halfway, `0` stays in the central 16:9 area |
| `[HUD] Keep` | HUD parts that stay in place, such as the reticle and enemy markers |
| `[Video] MaxZoom` | `100` never hides anything. `135` fills 21:9 but hides the top and bottom of the video |
| `[General] LogWidgets` | `1` writes the name of each screen to the log |
| `[General] ScanPerFrame` | Lower is lighter. Higher corrects new screens sooner |

**A menu looks wrong?** Set `LogWidgets=1`, open that menu, and look for its name in the log. Then try adding the name to `FullWidth` or `Ignore`.

## Uninstall

Delete `RomeoUltrawide.asi`, `RomeoUltrawide.ini`, `RomeoUltrawide.log` and `RomeoUltrawide-LICENSE.txt` from `SevGame\Binaries\Win64`. Delete `winmm.dll` too, unless another mod uses it.

## Troubleshooting

- **There is no log file:** the fix did not load. Check that `winmm.dll` and `RomeoUltrawide.asi` are both in `SevGame\Binaries\Win64`, and that your antivirus did not remove them.
- **The log says "The fix stays off":** a game update changed the code. Open an issue with the log.
- **Windows or the antivirus shows a warning:** the files have no paid digital signature and change the game in memory. The full source of the fix is in [src](src), and the checksum is in [SHA256SUMS.txt](download/SHA256SUMS.txt).
- **Something else looks wrong:** open an issue with a screenshot, your resolution and the log.

## Known limits

- Menu backgrounds are zoomed, so their top and bottom edges leave the screen. Text, buttons and pictures in front of them are not affected.
- A new screen can take a few frames to be corrected.
- Photo mode, added after game version 1.4.2, follows the general rules and has no special handling.

## For developers

Run `./build.sh` with mingw-w64. It creates `download/RomeoUltrawide.zip` and two test programs in `dist/tests`:

- `mock.exe` runs the fix on simulated game objects.
- `resolve.exe <SevGame-Win64-Shipping.exe>` checks, without starting the game, whether the fix finds what it needs in a game version.

## License

[MIT](LICENSE). This project includes work from other MIT projects, and their notices are in [LICENSE](LICENSE) and [licenses](licenses). Unofficial fan project. The game and the art on the cover belong to their owners.
