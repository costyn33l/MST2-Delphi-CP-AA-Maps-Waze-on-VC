AANAV 0.17 - CarPlay / Android Auto map in the 12.3" cluster
For Delphi MST2 STD2Nav: MST2_EU_VW_P0879D (used in a car), MST2_EU_VW_P0867D,
MST2_EU_VW_P0883D and MST2_EU_VW_P0891D (compared with the firmware, not yet tried in a car).
Other versions: write DETECT into ACTION.txt first, see below. Beta, at your own risk.
Full instructions: https://github.com/costyn33l/MST2-Delphi-CP-AA-Maps-Waze-on-VC

BEFORE
Car parked, engine running or battery charger connected, phone disconnected.
NavIgnore is included (aanav/navignore_vw.jar) and is installed together with the map.

INSTALL
1. Card in SD1, start the unit, wait 3 minutes. Green screen = no error, red screen = error.
2. Take the card out. RESULT.txt has to say INSTALLATION SUCCESSFUL.
3. Copy the folder BACKUP to your computer and keep it.
4. Ignition off, lock the car, wait 5 minutes. Start again, leave the unit on for 2 minutes.

USE
Open the factory map in the cluster, connect the phone, start a route.

MENU
Hold MENU about 10 seconds > Green Engineering Menu > aanav.
Size and theme: aanav-size-theme, then disconnect the phone and connect it again.

RESTORE
Menu: aanav-restore, step 1, step 2, restart the unit.
Card: write RESTORE into ACTION.txt, start the unit with the card, wait 3 minutes,
check for RESTORE SUCCESSFUL in RESULT.txt, restart.
Always restore before a software update of the unit.

SWITCH OFF
Menu: Mod OFF. Or an empty file named aanav-off on the card, put in before the start.
After three starts in a row shorter than 2 minutes the mod switches itself off.

THE MAP WAS GONE DURING A DRIVE
Put a card in, menu aanav: save log to SD card. The answer is in LOG, file history.txt.

OTHER SOFTWARE VERSION
DETECT in ACTION.txt checks the unit and changes nothing. RESULT.txt has the answer, UNIT.txt describes the unit.
If the mod seems to fit, INSTALL AUTO installs it. Nobody has tried these versions.

COMMANDS IN ACTION.txt
DETECT, INSTALL, INSTALL AUTO, RESTORE, ON, OFF, LOG, NAVIGNORE ON|OFF, SET key value:
  SET cpdpi 139|160|200|220|240|260|280|300|320    SET theme night|app
  SET scene app|map|old    SET layout top|left|right|auto    SET speed on|off
  SET card on|off          SET dpi 80..320                   SET margin normal|small|none
  SET limit 1500..12000 (0 = no limit)

LICENSE
Non-commercial use only. Contains parts of tetesh/mst2-delphi-mod (PolyForm Noncommercial 1.0.0),
Matze89x/mst2d-carplay-aid (MIT) and FFmpeg 6.1.5 (LGPL 2.1 or later); sources and license texts
are in the repository.
