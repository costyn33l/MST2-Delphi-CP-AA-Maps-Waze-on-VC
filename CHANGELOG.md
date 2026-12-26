# Changelog

## 0.17
- New: MST2_EU_VW_P0891D STD2Nav (MU0891) with CarPlay, Android Auto and NavIgnore (compared with the firmware, not yet tried in a car). 0.16 already recognised it by itself.
- Fixed: if a thread of the NavigationServer never came back from the encoder, the phone's map stayed off until the unit started again. Now the next picture takes over after three seconds.
- Fixed: `history.txt` showed wrong numbers for pictures that were left out.
- When a silent phone goes on by itself, its pictures are shown at once and not only after the next complete one.
- The record of a drive does not run out of room on long drives, and changing the view in the cluster does not use it up.
- A program has to run for ten minutes (not two) before earlier starts are forgotten.
- The archive contains `navignore_vw.jar`, nothing has to be copied to the card by hand any more.
- Google Maps in CarPlay has been tried in the car (photos and video in the README).

## 0.16
The map disappeared from the cluster after ten minutes of driving with 0.11. There was no log of that drive, so the cause is not known. This version removes the places where one single fault ended the map for the rest of the drive, and keeps a record for the next time.
- CarPlay: one damaged or too large picture no longer ends the map stream; it is left out and a complete picture is asked for.
- CarPlay: when the phone's stream goes silent, the phone is asked for a new picture, then to show its map again. After about 40 seconds without an answer the factory map comes back until the phone sends again.
- The program that makes the pictures is started again after every kind of failure, also when it hangs, and is not given up after eight failures.
- A program that ran for two minutes no longer counts towards the limit of four starts.
- The SD cards are only looked at in the first three minutes (off switch `aanav-off`), so a slow card cannot hold up the pictures.
- The last picture stays for up to 8 seconds instead of 3 when the bridge is held up.
- `history.txt` in the saved log: what happened during the last drives, also after the ignition was off, with the numbers of the half minute before the map was gone.

## 0.15
- New: MST2_EU_VW_P0883D STD2Nav with CarPlay, Android Auto and NavIgnore (compared with the firmware, not yet tried in a car).
- Android Auto of P0883D has another `libautoreceiver.so.1`; the installer picks the capture library made for it (`probe-0883.so`).
- For P0879D and P0867D nothing changes. There is no public 0.14.

## 0.13
- The installer recognises the software version. New: MST2_EU_VW_P0867D STD2Nav (compared with the firmware, not yet tried in a car).
- Versions that are not in the list are checked with the unit's own `hashes.txt` and by the code of the picture function; they are installed only with `INSTALL AUTO`.
- `DETECT` checks a unit without changing it and writes `UNIT.txt`.
- For P0879D nothing changes in the picture, the launchers or the capture libraries.

## 0.12
- Menu, messages and files on the card in English.
- `runHMI.sh` with NavIgnore is made on the unit from its own file; `navignore_vw.jar` is supplied by the user.
- First public version. Bridge, launchers and libraries work as in 0.11.

## 0.11
- CarPlay sizes 220, 240, 260, 280 and 300 dpi.

## 0.10
- Night colours: background was grey, because an iPhone sends luma from 0 to 255. The route keeps the colour of the app.
- Size: the cluster display is offered larger in millimetres too.

## 0.9
- CarPlay size can be chosen, night colours for apps that only send a day map, decoder with NEON.

## 0.8
- The phone is told that the cluster is in night mode.

## 0.7
- Map disappeared after some minutes (`memalign` of the unit), short flickers.

## 0.6
- A fault in the decoder no longer restarts the unit.

## 0.5
- No Thumb code any more.

## 0.4
- Factory navigation finds its map engine again.
