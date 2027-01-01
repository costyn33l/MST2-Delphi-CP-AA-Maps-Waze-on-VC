# Steering-wheel zoom — experimental CarPlay build

The feature is off by default. It targets the instrument cluster, not the
centre display. It does not change Android Auto. The checked-in SD image
does not include this feature.

    NavSD MapScale → original NavigationService → Wheel observer
    → /dev/shmem/aanav.zoom → CarPlay worker → changeMapZoomLevel

The Java overlay observes the signed first argument after a successful
setMapScaleSteps(int) or setMapScaleSteps(int,int) call. It does not consume
buttons or suppress factory navigation. A step is +1 or -1. A hold (127 or
-128) increments the corresponding counter once and sets a hold marker.
Zero clears the marker. The control is the vehicle's normal map-scale gesture.
The overlay does not reassign volume keys.

The overlay closes a temporary file in the same directory before renaming it
over the live snapshot. Each record contains two eight-digit decimal counters
(in, out) separated by a space (released), + (hold in) or - (hold out),
followed by LF. The legacy WheelZoom path is only for the host adapter.

The CarPlay worker starts repeats only on a fresh counter increment with
a matching hold marker. It sends at most seven extra steps, spaced by at
least 239 worker ticks (about 251 ms). A release cancels future repeats.
The worker checks the time since the previous frame before recording
progress, so a gap of 500 ticks (about 524 ms) resets the queue even when
the encoder has resumed by the next poll.
It waits for the CarPlay bridge to report a live generation
and for the factory encoder to copy frames. The first valid sample is a
baseline. Missing or invalid input, loss of visibility, a session change or
a stalled encoder discards pending input. The worker uses the pinned
library's cluster UUID and its existing send_command path. Direction 0 is
in, 1 is out. The 180-tick rate limit is about 189 ms on the worker clock.
The host-only navsd.h and wheel.h adapters are alternatives, not extra inputs.

## Build for a bench

Follow [the native prerequisites](../../docs/BUILDING.md). From source/:

    AANAV_WHEEL_ZOOM=1 ./build.sh
    JAVA_HOME=/path/to/jdk8 sh zoom/hmi/build.sh /path/to/MIBHMI.jar out/aanav-wheel.jar

Use the HMI jar from the exact firmware under test. The offline tool refuses
missing or unknown service calls and already instrumented classes. It builds
an overlay with only MapScale and the observer. Keep the generated firmware
class private. Load the overlay before stock MapScale on the bench HMI class
path. Do not combine it with another WheelZoom producer. The SD installer
does not install the overlay or change the NavIgnore jar. Rebuild and deploy the
overlay, bridge and capture library together. Earlier overlays cannot
drive this worker. The experimental ELF adds a separate
read/execute segment; QNX loader compatibility still needs a device test.

## Tests from source/

    cc -std=c11 -Wall -Wextra -Werror -pedantic zoom/test.c -o /tmp/test-zoom
    /tmp/test-zoom
    JAVA_HOME=/path/to/jdk8 sh zoom/hmi/test.sh
    AANAV_WHEEL_ZOOM=1 python3 nightfix/fix.py inputs/tetesh/libcp111-hooks.so /tmp/zoom.so
    python3 nightfix/test_night.py /tmp/zoom.so

The Java test uses a synthetic HMI. The ARM test uses Unicorn with a mock
phone. Neither establishes that the iPhone app accepts the command.
On a stationary bench, verify same-directory replacement on QNX and check
that the CarPlay process can read the snapshots. Test both directions,
release, reversal, an encoder pause and reconnect during a hold.
Confirm the counters change and test Apple Maps, Google Maps and Waze
separately. Verify the centre display is unchanged and that factory navigation
still handles scale when the phone map is hidden.

References: [NavSD and CarPlay protocol](https://github.com/1mikew/mst2-altscreen-carplay/blob/main/docs/CLUSTER-ZOOM.md)
and [WheelZoom counter format](https://github.com/orzech1994/mst2d-carplay-aid/blob/main/hmi/src/mst2/eu/cluster/WheelZoom.java).
