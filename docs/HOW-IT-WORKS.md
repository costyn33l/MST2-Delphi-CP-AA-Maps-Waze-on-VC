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
- **Faults.** The unit restarts itself when an unknown program crashes. The decoder therefore catches its own faults, ends normally and is started again by a small watcher.
- **Size.** An iPhone always draws 2 pixels per point on a CarPlay display. The only way to smaller signs is a larger display: the phone is offered up to 1840x1104 instead of 800x480, and the bridge reduces the picture. The size in millimetres is raised as well, so that the density stays the same. `320 * 800 / width` gives the dpi number of the menu.
- **Night.** The cluster display is offered with `nightMode = true` and the phone is told so by command as well. If the map is light nevertheless, the colours are changed: the background becomes dark, what differs from it becomes lighter, strong colours stay. Panels that are dark already (next turn) are found and left alone.
- **Range.** An iPhone sends luma from 0 to 255 and says so in the stream; the cluster expects 16 to 235. The bridge converts it.
- **Traffic limit.** A phone map has more detail than the factory map. The coded size is counted, and above the limit the last picture is kept a little longer.

## Things about this unit that cost time

- QNX 6.5 on this unit does not run **Thumb** code. gcc's default libgcc and libm for `cortex-a8` contain it; `build.sh` picks the ARM versions and refuses any Thumb symbol.
- `memalign` of the unit's libc can return less memory than asked for. It is not used (`src/shim.c`).
- The NEON code of FFmpeg contains a few 2 and 4 byte accesses to unaligned addresses. `ffpatch/arm-aligned.patch` removes them.
- `runHMI.sh` must keep its length and CRC32.
