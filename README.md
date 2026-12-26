# MST2 Delphi: CarPlay / Android Auto maps in the 12.3" Virtual Cockpit

**English** | [Română](README.ro.md)

Shows the navigation map of the phone (Waze, Apple Maps, Google Maps) in the VW 12.3" digital cluster, in place of the factory map, on a Delphi MST2 head unit (MIB2 Standard). CarPlay and Android Auto. Everything is installed from one SD card, with backup, a menu in the green engineering menu and a complete restore.

![Google Maps from CarPlay in the cluster, with the route](docs/images/car-google-maps.jpg)

*Google Maps from CarPlay in the cluster and on the head unit, MST2_EU_VW_P0879D.*

![Google Maps from CarPlay while driving](docs/images/car-google-maps.gif)

*While driving. [Video](docs/video/car-google-maps.mp4) (no sound).*

> [!WARNING]
> **Beta, tested in one car with one firmware.** Other versions are recognised, but nobody has driven with them yet. It replaces programs on the head unit. If you do not know how you would recover the unit, do not install it. No warranty, everything is at your own risk. Not affiliated with VW, Aptiv/Delphi, Apple, Google or Waze.

## Compatibility

| | Supported |
|---|---|
| Head unit | Delphi MST2 with factory navigation (**STD2Nav**), see the versions below |
| Cluster | 12.3" AID, tested with **3G0920791C**, HW 407, SW 3195 |
| Tried in the car | CarPlay with Waze, Apple Maps and Google Maps (iPhone 13 Pro, iPhone 18 Pro), Android Auto |

| Software (STD2Nav) | State |
|---|---|
| **MST2_EU_VW_P0879D**, MU 0879 | Used in a car with 0.11. 0.17 has been tested in the simulator and is not yet confirmed in the car |
| **MST2_EU_VW_P0867D**, MU 0867 | Compared with the firmware file by file and tested in the simulator, **not yet tried in a car** |
| **MST2_EU_VW_P0883D**, MU 0883 | Compared and simulated like P0867D, **not yet tried in a car**. Uses the Android Auto library that tetesh made for MU 0883, which they list as not yet tested in a vehicle either |
| **MST2_EU_VW_P0891D**, MU 0891 | Compared and simulated like P0867D, **not yet tried in a car**. Same CarPlay and Android Auto libraries as P0879D |
| Other STD2Nav versions | Recognised by the installer if they fit, see below. Never tried. |

**The installer finds out by itself what it is running on.** It never installs on something it does not understand:

1. A version of the table is recognised by the SHA-256 of its programs.
2. For any other version it compares the programs with the list of checksums that every firmware leaves on the unit (`hashes.txt`), looks for the picture function of the NavigationServer by its code, and checks the CarPlay libraries. If everything fits, it says so, but only installs if you write **`INSTALL AUTO`** into `ACTION.txt`.
3. If one of these parts is missing or different, it says `REFUSED` and **changes nothing**. If only the Android Auto library or the HMI version is unknown, only that part (Android Auto map, NavIgnore) is left out.

**To check a unit without changing anything**, write `DETECT` into `ACTION.txt`. `RESULT.txt` has the answer and `UNIT.txt` a description of the unit (names, sizes and checksums only). For a version that is refused, open an issue with `UNIT.txt`.

![Cluster with the phone's map and the software version of the unit](docs/images/car-version.jpg)

*The car it was made in: MST2_EU_VW_P0879D, MU 0879, unit 3Q0035874C. On the unit: software update > versions.*

Not supported: units without factory navigation (STD2, STD2Plus), because the phone's map takes the place of the factory map picture. For STD2Plus have a look at [tetesh/mst2-delphi-mod](https://github.com/tetesh/mst2-delphi-mod). The 10.25" cluster has not been tried.

## What you need

1. **A unit that starts `delphi.sh` from the SD card.** This is what the Congo + Duke MST2 activator sets up. It is a separate project and not included here.
2. **The factory map visible in the cluster.** The phone's map takes the place of the factory map picture, so the factory map has to work first (map SD card in SD2).
3. An SD card, FAT32, not write protected, with at least 100 MB free.

**NavIgnore is included** (`aanav/navignore_vw.jar`, from the Delphi SD package by [lprot](https://www.drive2.ru/b/647754736589611644/)) and is installed together with the map. It keeps the factory navigation running while the phone navigates.

> [!IMPORTANT]
> `navignore_vw.jar` consists of modified classes of the factory software. It is only here because this repository is private: do not pass it on publicly, and see [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) before making the repository public.

## Installation

1. Park the car. Engine running or a battery charger connected, **phone disconnected**.
2. Download **[aanav-0.17-sdcard.zip](https://github.com/costyn33l/MST2-Delphi-CP-AA-Maps-Waze-on-VC/raw/main/download/aanav-0.17-sdcard.zip)** and unpack it to the root of the SD card. (The folder [`sdcard`](sdcard) of this repository has the same files.) The card then looks like this:

   ```
   delphi.sh
   ACTION.txt
   README.txt
   CITESTE.txt
   aanav/
   ```
3. Put the card into **SD1** and start the unit. Wait **3 minutes**. A green screen means that the script ended without an error, a red one means an error. The screen stays until the next restart.
4. Take the card out and open `RESULT.txt`. It has to say **`INSTALLATION SUCCESSFUL`**. With `REFUSED` or `NOT INSTALLED` nothing is active, and the line above says why.
5. **Copy the folder `BACKUP` from the card to your computer and keep it.** These are the original files of your unit.
6. Switch the ignition off, lock the car and wait **5 minutes**, so that the unit and the cluster really shut down.
7. Start the car and leave the unit on for at least 2 minutes. This confirms the start (see *Protection* below).

**Update:** delete `delphi.sh`, `ACTION.txt` and the folder `aanav` from the card, copy the new files and repeat the steps. Settings are kept.

## Use

1. Open the factory map in the cluster.
2. Connect the phone by cable, open CarPlay or Android Auto and start a route in Waze, Apple Maps or Google Maps.
3. After a few seconds the phone's map replaces the factory map. When the phone is disconnected, the factory map returns.

Make all settings while parked.

## Menu

Hold **MENU** for about 10 seconds > Green Engineering Menu > **aanav**. If the green menu does not open, developer mode has to be switched on in module 5F (VCDS, OBDeleven and similar).

| Screen | What it does |
|---|---|
| `aanav` | Status, unit and software version, full check, Mod ON / OFF, save log to SD card |
| `aanav-carplay` | Map with or without directions, position of the directions, speed limit |
| `aanav-size-theme` | **CarPlay size: 139 to 320 dpi**; theme: always night, or chosen by the app |
| `aanav-androidauto` | Turn card, size |
| `aanav-picture` | Margins, limit for the video traffic to the cluster |
| `aanav-navignore` | NavIgnore ON / OFF |
| `aanav-restore` | Step 1 checks the originals, step 2 puts everything back |

![Sizes and themes](docs/images/size-and-theme.png)

*Sizes and themes compared: a drawn test map, run through the real picture code.*

<img src="docs/images/menu-0.10.jpg" width="420" alt="Screen aanav-size-theme in the green menu">

*The screen `aanav-size-theme` in the car, photographed with version 0.10. The menu has been in English since 0.12, and there are more sizes since 0.11.*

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
- An empty file named `aanav-off` on the SD card also switches the mod off. The card has to be in when the unit starts.
- If the decoder fails, the factory map comes back and the decoder is started again. The unit is not restarted.

## Problems

| What you see | What to do |
|---|---|
| `REFUSED: ... is not the factory file` | The file was changed by another mod. Restore that one first. |
| `REFUSED: ... is another version than the one this mod knows`, `the picture function was found 0 times` | This firmware does not fit. Open an issue with `UNIT.txt`. |
| `REFUSED: this version was recognised by itself` | It seems to fit, but nobody has tried it. `INSTALL AUTO` installs it anyway, at your own risk. |
| `REFUSED: navignore_vw.jar is missing` | The folder `aanav` was not copied completely. Unpack the archive again. |
| `REFUSED: another cluster map mod is installed` | Uninstall that one first. |
| The factory map does not appear in the cluster | `aanav-navignore` > OFF, restart. If that does not help: restore. |
| The phone's map does not appear | The factory map has to be open in the cluster. Look at `aanav` > Status. |
| The map stutters | `aanav-size-theme` > 200 dpi or more, reconnect the phone. Then `aanav-picture` > 3500 kbit/s. |
| Size or theme does not change | Disconnect the phone and connect it again. `aanav` > Status shows the size asked for and the size received. |
| The green screen stays with the card in | Restart without the card. The card is only needed for installing and for logs. |

**The map was gone during a drive:** the unit writes down what happened and keeps it when the ignition is off. Put a card in and choose *save log to SD card* in the menu `aanav`; the answer is in `LOG/start-…/history.txt`.

**Report a problem:** leave the card in SD1 and drive or test for a few minutes, or save the log as above. Then open an issue with `RESULT.txt`, the folders `LOG` and `DIAG`, and a photo. **Never upload `BACKUP` or `CRASHES`**: they contain factory programs, and crash reports can contain personal data.

## Commands in ACTION.txt

`DETECT`, `INSTALL`, `INSTALL AUTO`, `RESTORE`, `ON`, `OFF`, `LOG`, `NAVIGNORE ON|OFF`, `SET key value`:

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
