# MST2 Delphi: CarPlay / Android Auto maps in the 12.3" Virtual Cockpit

**English** | [Română](README.ro.md)

Shows the navigation map of the phone (Waze, Apple Maps, Google Maps) in the VW 12.3" digital cluster, in place of the factory map, on a Delphi MST2 head unit (MIB2 Standard). CarPlay and Android Auto. Everything is installed from one SD card, with backup, a menu in the green engineering menu and a complete restore.

![Sizes and themes](docs/images/size-and-theme.png)

*Drawn test map, run through the real picture code. Not a photo of a car.*

> [!WARNING]
> **Beta, made for one exact firmware and tested in one car.** It replaces programs on the head unit. If you do not know how you would recover the unit, do not install it. No warranty, everything is at your own risk. Not affiliated with VW, Aptiv/Delphi, Apple, Google or Waze.

## Compatibility

| | Supported |
|---|---|
| Head unit | Delphi MST2 with factory navigation (**STD2Nav**), MU **0879**, software **MST2_EU_VW_P0879D**, variant 17268 |
| Cluster | 12.3" AID, tested with **3G0920791C**, HW 407, SW 3195 |
| Tried in the car | CarPlay with Waze and Apple Maps (iPhone 13 Pro, iPhone 18 Pro), Android Auto. Google Maps in CarPlay should work the same way, but has not been tried. |

The installer compares the factory files with their SHA-256 and **refuses every other version without changing anything**. Other units (without navigation, other MU numbers, 10.25" cluster) are not supported; have a look at [tetesh/mst2-delphi-mod](https://github.com/tetesh/mst2-delphi-mod).

## What you need

1. **A unit that starts `delphi.sh` from the SD card.** This is what the Congo + Duke MST2 activator sets up. It is a separate project and not included here.
2. **The factory map visible in the cluster.** The phone's map takes the place of the factory map picture, so the factory map has to work first (map SD card in SD2).
3. **`navignore_vw.jar`** (NavIgnore). It keeps the factory navigation running while the phone navigates. It contains modified classes of the factory software, so it is not published here. It is in the Delphi SD package by [lprot](https://www.drive2.ru/b/647754736589611644/), as `patch/java/navignore_vw.jar`:
   - 23,733 bytes
   - SHA-256 `115ed7618194157955e9bbd6061c2629951ae30c910a5636e4c3562d948c5984`
   - Not needed if this NavIgnore is already installed on the unit.
4. An SD card, FAT32, not write protected, with at least 100 MB free.

## Installation

1. Park the car. Engine running or a battery charger connected, **phone disconnected**.
2. Download **[aanav-0.12-sdcard.zip](https://github.com/costyn33l/MST2-Delphi-CP-AA-Maps-Waze-on-VC/raw/main/download/aanav-0.12-sdcard.zip)** and unpack it to the root of the SD card. (The folder [`sdcard`](sdcard) of this repository has the same files.) The card then looks like this:

   ```
   delphi.sh
   ACTION.txt
   README.txt
   CITESTE.txt
   aanav/
   ```
3. Copy `navignore_vw.jar` into the folder `aanav` on the card.
4. Put the card into **SD1** and start the unit. Wait **3 minutes**. A green screen means that the script ended without an error, a red one means an error. The screen stays until the next restart.
5. Take the card out and open `RESULT.txt`. It has to say **`INSTALLATION SUCCESSFUL`**. With `REFUSED` or `NOT INSTALLED` nothing is active, and the line above says why.
6. **Copy the folder `BACKUP` from the card to your computer and keep it.** These are the original files of your unit.
7. Switch the ignition off, lock the car and wait **5 minutes**, so that the unit and the cluster really shut down.
8. Start the car and leave the unit on for at least 2 minutes. This confirms the start (see *Protection* below).

**Update:** delete `delphi.sh`, `ACTION.txt` and the folder `aanav` from the card, copy the new files and repeat the steps. Settings are kept. `navignore_vw.jar` is not needed again.

## Use

1. Open the factory map in the cluster.
2. Connect the phone by cable, open CarPlay or Android Auto and start a route in Waze, Apple Maps or Google Maps.
3. After a few seconds the phone's map replaces the factory map. When the phone is disconnected, the factory map returns.

Make all settings while parked.

## Menu

Hold **MENU** for about 10 seconds > Green Engineering Menu > **aanav**. If the green menu does not open, developer mode has to be switched on in module 5F (VCDS, OBDeleven and similar).

| Screen | What it does |
|---|---|
| `aanav` | Status, full check, Mod ON / OFF, save log to SD card |
| `aanav-carplay` | Map with or without directions, position of the directions, speed limit |
| `aanav-size-theme` | **CarPlay size: 139 to 320 dpi**; theme: always night, or chosen by the app |
| `aanav-androidauto` | Turn card, size |
| `aanav-picture` | Margins, limit for the video traffic to the cluster |
| `aanav-navignore` | NavIgnore ON / OFF |
| `aanav-restore` | Step 1 checks the originals, step 2 puts everything back |

- **A smaller dpi number means smaller signs and more map.** A new size or theme takes effect the next time the phone is connected.
- 139 dpi has about the same size as Android Auto, but is the most work for the unit. If the map stutters, choose 200 dpi or more. If the unit cannot keep up, it goes down one size by itself at the next connection.
- **Always night:** the phone is told that the cluster is in night mode. If the app (Waze) still sends its day map, the unit changes the colours itself. The route keeps the colour of the app.

## Restore

Either way everything is put back, checked by SHA-256, and NavIgnore is removed as well:

- **Green menu:** `aanav-restore` > step 1 > step 2, then restart. Works without the card.
- **SD card:** write `RESTORE` into `ACTION.txt`, start the unit with the card, wait 3 minutes, check for `RESTORE SUCCESSFUL` in `RESULT.txt`, restart.

If NavIgnore had been on the unit before and no original `runHMI.sh` exists any more, NavIgnore stays; the installer says so.

**Always restore before a software update of the unit.**

## Protection

- No factory file is replaced before a verified copy of it lies on the unit **and** on the card.
- After three starts in a row that are shorter than 2 minutes, the mod switches itself off at the fourth, including NavIgnore. So do not make three short starts in a row. Switch it on again with *Mod ON*.
- An empty file named `aanav-off` on the SD card also switches the mod off.
- If the decoder fails, the factory map comes back and the decoder is started again. The unit is not restarted.

## Problems

| What you see | What to do |
|---|---|
| `REFUSED: ... differs from P0879D` | Other firmware or a file changed by another mod. Not supported. |
| `REFUSED: navignore_vw.jar is missing` | Copy it into the folder `aanav` on the card. |
| `REFUSED: another cluster map mod is installed` | Uninstall that one first. |
| The factory map does not appear in the cluster | `aanav-navignore` > OFF, restart. If that does not help: restore. |
| The phone's map does not appear | The factory map has to be open in the cluster. Look at `aanav` > Status. |
| The map stutters | `aanav-size-theme` > 200 dpi or more, reconnect the phone. Then `aanav-picture` > 3500 kbit/s. |
| Size or theme does not change | Disconnect the phone and connect it again. `aanav` > Status shows the size asked for and the size received. |
| The green screen stays with the card in | Restart without the card. The card is only needed for installing and for logs. |

**Report a problem:** leave the card in SD1 and drive or test for a few minutes. Then open an issue with `RESULT.txt`, the folders `LOG` and `DIAG`, and a photo. **Never upload `BACKUP` or `CRASHES`**: they contain factory programs, and crash reports can contain personal data.

## Commands in ACTION.txt

`INSTALL`, `RESTORE`, `ON`, `OFF`, `LOG`, `NAVIGNORE ON|OFF`, `SET key value`:

| Key | Values |
|---|---|
| `cpdpi` | 139, 160, 200, 220, 240, 260, 280, 300, 320 |
| `theme` | night, app |
| `scene` | app, map, old |
| `layout` | top, left, right, auto |
| `speed` | on, off |
| `card` | on, off (Android Auto turn card) |
| `dpi` | 80 to 320 (Android Auto) |
| `margin` | normal, small, none |
| `limit` | 1500 to 12000 kbit/s, 0 = no limit |

## What is changed on the unit

- `bin/NavigationServer`, `bin/CarPlay`, `bin/AndroidAuto` are replaced by small launchers. They start the untouched originals together with the mod, or without it whenever something is doubtful.
- `hmi/HMI/runHMI.sh` gets the one line for NavIgnore. It is made from the unit's own file and keeps its length and CRC32.
- New: `/extbin/apps/aanav`, `NavActiveIgnore.jar`, `AANAV.esd` (green menu), `mst2-projection.conf`.
- Not changed: `rc`, `procman`, the cluster, codings.

How it works, and how to build it: [docs/HOW-IT-WORKS.md](docs/HOW-IT-WORKS.md), [docs/BUILDING.md](docs/BUILDING.md).

## Credits

- [tetesh/mst2-delphi-mod](https://github.com/tetesh/mst2-delphi-mod): the libraries that take the cluster map from CarPlay and Android Auto. Without them this project would not exist.
- [Matze89x/mst2d-carplay-aid](https://github.com/Matze89x/mst2d-carplay-aid) and [cartellone99/delphi-carplay-cluster-bridge](https://github.com/cartellone99/delphi-carplay-cluster-bridge): the place in the NavigationServer where the picture is handed over, and the hook code.
- [luka-dev/mib2q-carplay-rgi](https://github.com/luka-dev/mib2q-carplay-rgi): documentation about larger cluster displays and night mode.
- NavIgnore: noLive, Alexnev1, lprot; original idea by Andrew Leech. Congo and Duke: MST2 activator.
- [FFmpeg](https://ffmpeg.org): H.264 decoder.

## License

Non-commercial use only, see [LICENSE.md](LICENSE.md) and [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md). Do not sell this, and do not sell its installation.
