#!/usr/bin/env python3
"""writes the green menu screens (engineering screen definition of the unit's own GEM)"""
import sys
CMD = "/bin/ksh /extbin/apps/aanav/menu.sh "
S = [
 ("AANAV", "Main", [("Status", "status"), ("Unit and software version", "unit"), ("Full check (20 s)", "check"), ("Mod ON", "on"), ("Mod OFF (VW map)", "off"),
                    ("Save log to SD card", "savelog")]),
 ("AANAV-CarPlay", "AANAV", [("View: map + directions of the app (default)", "set scene app"), ("View: map only", "set scene map"), ("View: compatibility", "set scene old"),
                    ("Directions: top (default)", "set layout top"), ("Directions: left", "set layout left"), ("Directions: right", "set layout right"), ("Directions: automatic", "set layout auto"),
                    ("Speed limit: shown", "set speed on"), ("Speed limit: hidden (default)", "set speed off")]),
 ("AANAV-Size-Theme", "AANAV", [("CarPlay 139 dpi, like Android Auto (default)", "set cpdpi 139"), ("CarPlay 160 dpi", "set cpdpi 160"),
                    ("CarPlay 200 dpi", "set cpdpi 200"), ("CarPlay 220 dpi", "set cpdpi 220"), ("CarPlay 240 dpi", "set cpdpi 240"),
                    ("CarPlay 260 dpi", "set cpdpi 260"), ("CarPlay 280 dpi", "set cpdpi 280"), ("CarPlay 300 dpi", "set cpdpi 300"),
                    ("CarPlay 320 dpi, iPhone default", "set cpdpi 320"),
                    ("Theme: always night (default)", "set theme night"), ("Theme: chosen by the app", "set theme app")]),
 ("AANAV-AndroidAuto", "AANAV", [("Turn card: shown (default)", "set card on"), ("Turn card: hidden", "set card off"),
                    ("Size 110 dpi", "set dpi 110"), ("Size 134 dpi (default)", "set dpi 134"), ("Size 160 dpi", "set dpi 160"), ("Size 200 dpi", "set dpi 200")]),
 ("AANAV-Picture", "AANAV", [("Margins: normal (default)", "set margin normal"), ("Margins: small", "set margin small"), ("Margins: none", "set margin none"),
                    ("Video traffic 3500 kbit/s (lowest)", "set limit 3500"), ("Video traffic 5000 kbit/s (default)", "set limit 5000"),
                    ("Video traffic 7000 kbit/s", "set limit 7000"), ("Video traffic unlimited", "set limit 0")]),
 ("AANAV-NavIgnore", "AANAV", [("NavIgnore ON", "navignore on"), ("NavIgnore OFF", "navignore off")]),
 ("AANAV-Restore", "AANAV", [("Step 1: prepare the restore", "restore1"), ("Step 2: RESTORE EVERYTHING TO ORIGINAL", "restore2")]),
]
out = ["# AANAV: phone map in the cluster, Delphi MST2 STD2Nav", ""]
for name, parent, rows in S:
    out += ["screen %s %s" % (name, parent), ""]
    for label, args in rows:
        out += ["script", 'value sys 1 0x0102 "%s%s"' % (CMD, args), 'label "%s"' % label, ""]
open(sys.argv[1], "w", newline="\n").write("\n".join(out))
open(sys.argv[2], "w").write("\n".join(a for _, _, r in S for _, a in r) + "\n") if len(sys.argv) > 2 else None
