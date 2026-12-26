# How it works

```
iPhone / Android phone
   | second video stream (H.264), meant for the cluster
   v
CarPlay / AndroidAuto process on the unit
   libcp111-hooks.so / probe.so (tetesh): offer a cluster display to the phone, put the stream into shared memory
   v
aanav-bridge: decodes, reduces to 800x480, night colours, leaves NV12 pictures in shared memory
   v
NavigationServer with libaanav_feed.so: copies the newest picture over the factory map, just before the factory encoder
   v
factory encoder -> MOST -> cluster
```

- **Nothing is sent to the cluster by the mod.** The factory path stays as it is, only the picture inside it changes. This is why the factory map has to be open in the cluster, and why NavIgnore is needed: without it the factory navigation stops as soon as the phone navigates.
- **Launchers.** `NavigationServer`, `CarPlay` and `AndroidAuto` are replaced by small programs that start the original with `LD_PRELOAD`, or without it whenever something is doubtful. The original `NavigationServer` has to lie in a folder directly below `/extbin/apps`, because it looks for its map engine in `../lib`. It also has to keep its name, because the system restarts the unit when a program ends that is not in `platform_restart.cfg`.
- **Versions.** Nothing in the NavigationServer has a name, so the function that hands the picture to the encoder is recognised by its 223 instructions (`src/encode.h`). It is identical in P0867D (`0x252308`), P0879D and P0883D (both `0x252758`) and P0891D (`0x252460`). Between these versions CarPlay and Android Auto differ only in their build date, and `libAirPlay.so` and `libAirPlaySupport.so` are the same files. `libautoreceiver.so.1` is the same in P0867D, P0879D and P0891D, but another one in P0883D. The capture library is bound to it by address, so there are two: `probe.so` and `probe-0883.so`. Every firmware leaves `/extbin/apps/hashes.txt` on the unit, with a SHA-1 for every 512 KB of every file: this shows whether a program is the untouched original, also for a version nobody has seen before (`src/detect.h`).
- **Faults.** The unit restarts itself when an unknown program crashes. The decoder therefore catches its own faults, ends normally and is started again by a small watcher. The same happens when its main loop does not come round within 15 seconds.
- **A stream that survives.** The capture library ends the whole map stream when one picture is damaged or larger than 250,000 bytes, and nothing opens it again until the phone is connected anew. `nightfix/night.c` sits in front of the two calls: such a picture is read, run through the cipher so that it stays in step, and left out. The library then asks the phone for a complete picture by itself.
- **Silence.** A phone sends pictures all the time, also when the car stands. After 6 seconds without any, a fresh one is asked for; after the third question `showUI` is sent once more; after the sixth the factory map is shown again.
- **Flight recorder.** `/dev/shmem` is empty after the ignition was off. The few lines that matter go to `/persistence/aanav.log` (at most two files of 96 KB). One line of numbers a second stays in memory and is only written when the map is gone (`src/box.c`).
- **Size.** An iPhone always draws 2 pixels per point on a CarPlay display. The only way to smaller signs is a larger display: the phone is offered up to 1840x1104 instead of 800x480, and the bridge reduces the picture. The size in millimetres is raised as well, so that the density stays the same. `320 * 800 / width` gives the dpi number of the menu.
- **Night.** The cluster display is offered with `nightMode = true` and the phone is told so by command as well. If the map is light nevertheless, the colours are changed: the background becomes dark, what differs from it becomes lighter, strong colours stay. Panels that are dark already (next turn) are found and left alone.
- **Range.** An iPhone sends luma from 0 to 255 and says so in the stream; the cluster expects 16 to 235. The bridge converts it.
- **Traffic limit.** A phone map has more detail than the factory map. The coded size is counted, and above the limit the last picture is kept a little longer.

## Things about this unit that cost time

- QNX 6.5 on this unit does not run **Thumb** code. gcc's default libgcc and libm for `cortex-a8` contain it; `build.sh` picks the ARM versions and refuses any Thumb symbol.
- `memalign` of the unit's libc can return less memory than asked for. It is not used (`src/shim.c`).
- The NEON code of FFmpeg contains a few 2 and 4 byte accesses to unaligned addresses. `ffpatch/arm-aligned.patch` removes them.
- `runHMI.sh` must keep its length and CRC32. For NavIgnore empty lines make room for one more line, and four letters in a comment at the end bring the CRC32 back.
