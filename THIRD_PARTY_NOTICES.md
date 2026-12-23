# Parts by others

| Part | From | License |
|---|---|---|
| `sdcard/aanav/libcp111-hooks.so` | [tetesh/mst2-delphi-mod](https://github.com/tetesh/mst2-delphi-mod) 1.0.3, **modified** with `source/nightfix` (size and night mode of the cluster display) | PolyForm Noncommercial 1.0.0 |
| `sdcard/aanav/probe.so` | tetesh/mst2-delphi-mod 1.0.3, **modified** with `source/probefix` (Thumb division routines replaced by ARM ones) | PolyForm Noncommercial 1.0.0 |
| `source/src/bounded_ring.c`, `bounded_ring.h`, `cp111_most_wire.h`, `r16_wire.h` | tetesh/mst2-delphi-mod, unchanged | GPL-2.0-or-later or PolyForm Noncommercial 1.0.0; used here under PolyForm Noncommercial |
| `source/src/r14_focus_wire.h`, `source/nightfix/aid10_offer.h` | tetesh/mst2-delphi-mod, unchanged | PolyForm Noncommercial 1.0.0 |
| `source/src/dcc_*.c`, `dcc_*.h`, `runtime_hook.c`; address and method in `feed.c` | [Matze89x/mst2d-carplay-aid](https://github.com/Matze89x/mst2d-carplay-aid), derived from [cartellone99/delphi-carplay-cluster-bridge](https://github.com/cartellone99/delphi-carplay-cluster-bridge); one field added in `dcc_nv12.h` | MIT: [mst2d-carplay-aid](LICENSES/MIT-mst2d-carplay-aid.txt), [delphi-carplay-cluster-bridge](LICENSES/MIT-delphi-carplay-cluster-bridge.txt) |
| H.264 decoder in `sdcard/aanav/aanav-bridge` | [FFmpeg](https://ffmpeg.org) 6.1.5, **modified** with `source/ffpatch/arm-aligned.patch` | [LGPL 2.1 or later](LICENSES/LGPL-2.1-or-later.txt) |

**FFmpeg:** the complete source used for the build is in `source/third_party/ffmpeg-6.1.5.tar.xz` (without the reference files of its test suite), the change is in `source/ffpatch`, and `source/ffbuild.sh` and `source/build.sh` build and link the program again, also with a changed FFmpeg. No GPL parts of FFmpeg are switched on.

tetesh permits the ordinary sale of a personal head unit or car with the mod installed; see his [commercial policy](https://github.com/tetesh/mst2-delphi-mod/blob/main/COMMERCIAL-POLICY.md).

## Not included

- Factory programs, factory scripts and firmware. The installer only holds their sizes and SHA-256. The changed `runHMI.sh` is made on the unit from its own file; only the added line is in this project (`source/src/hmi_delta.h`).
- `navignore_vw.jar`, because it consists of modified factory classes.
- The MST2 activator.

The ideas for the larger cluster display and for the night flag come from the documentation of [luka-dev/mib2q-carplay-rgi](https://github.com/luka-dev/mib2q-carplay-rgi) (GPL-3.0). No code was taken over.
