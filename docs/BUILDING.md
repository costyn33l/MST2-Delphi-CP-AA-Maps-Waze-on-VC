# Building

The binaries in `sdcard/` are the result of these steps, byte for byte.

Needed: Linux, `gcc-arm-none-eabi` with newlib (13.2.1 was used), `make`, `patch`, `python3`, `xz`. No QNX SDK.

1. Put three files of [tetesh/mst2-delphi-mod](https://github.com/tetesh/mst2-delphi-mod) **1.0.3** into `source/inputs/tetesh`. They are in its SD package, in the profiles for P0879D and P0883D, menu bank `aid-12`:

   | File | Path in the package below `extbin/apps` | SHA-256 |
   |---|---|---|
   | `libcp111-hooks.so` | `lib/` | `11c4ceb474777050969919262d920b9efe926e48b3e695f00d753272288f2e71` |
   | `probe.so` | `bin/.aa-second-probe-live-r1/` | `b6ccc183254d2c4dc31dc446d852edf43e587991075d1af329396aafc599160f` |
   | `probe-0883.so` | profile P0883D: `bin/.aa-second-probe-live-r1/probe.so` | `061cafc55c7962f3fb07ab086912e9e28d8842b3e04ec721835470a158c03eb5` |

2. Run:

   ```sh
   cd source
   ./ffbuild.sh      # FFmpeg decoder, once
   ./build.sh        # everything else, into out/
   ./make_card.sh    # fills ../sdcard
   ```

| Folder | Content |
|---|---|
| `src` | `tool.c` installer and menu commands, `launch.c` launchers, `bridge.c` + `cp.c` bridge, `view*.c` size and colours, `feed.c` hand-over in the NavigationServer, `guard.c` faults |
| `gem` | green menu screens |
| `nightfix`, `probefix` | changes to the libraries of tetesh |
| `unit` | scripts that run on the unit |
| `ffpatch`, `third_party` | FFmpeg and the change to it |
| `test/picture` | draws a map as an iPhone sends it and shows what the cluster gets: `run.sh 980 588` |

`nightfix/test_night.py out/libcp111-hooks.so` runs the changed library in an emulator (`pip install unicorn`).

`src/factory.h` is the list of known versions, `src/detect.h` recognises the others. To add a version to the list, compare its firmware first: the picture function (`src/encode.h`), `libAirPlay.so`, `libAirPlaySupport.so`, `libautoreceiver.so.1`, and the five HMI classes that NavIgnore replaces.

For the optional CarPlay steering-wheel zoom bench build, see [cluster zoom](../source/zoom/README.md).
