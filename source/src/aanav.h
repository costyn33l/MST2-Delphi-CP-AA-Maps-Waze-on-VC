#ifndef AANAV_H
#define AANAV_H
#include <stdint.h>
#define AANAV_VERSION "0.17"
#define AANAV_ROOT "/extbin/apps/aanav"
/* The NavigationServer finds its own files from the folder it lies in: SignalMapperNavServer.cfg loads the map engine and nine more
 * modules as "../lib/...", CTracer.conf is looked for beside it. So its original has to lie in a folder directly below /extbin/apps,
 * and it keeps its name, because the SystemManager restarts the whole unit for programs that are not in platform_restart.cfg. */
#define AANAV_ORIG_NAV AANAV_ROOT "/NavigationServer"
#define AANAV_OLD_NAV AANAV_ROOT "/orig/NavigationServer"      /* where 0.1 to 0.3 had put it */
#define AANAV_ORIG_AA AANAV_ROOT "/orig/AndroidAuto"
#define AANAV_ORIG_CP AANAV_ROOT "/orig/CarPlay"
#define AANAV_FEED AANAV_ROOT "/libaanav_feed.so"
#define AANAV_PROBE AANAV_ROOT "/probe.so"
#define AANAV_CPLIB AANAV_ROOT "/libcp111-hooks.so"
#define AANAV_BRIDGE "/extbin/apps/bin/.aa-live-permanent-r1/aa-live-codec"
#define AANAV_BOOT_ID "/dev/shmem/aa-permanent-boot.identity"   /* 16 hex digits and a newline, mode 0600: read by both capture libraries */
#define AANAV_OFF_FLASH AANAV_ROOT "/disabled"
#define AANAV_OFF_RAM "/dev/shmem/aanav.off"
#define AANAV_SET AANAV_ROOT "/setari"             /* the user's settings, see set.c */
#define AANAV_MENU AANAV_ROOT "/menu.sh"
#define AANAV_JOURNAL "/persistence/aanav.cnt"      /* one digit: starts of the unit that were not confirmed */
#define AANAV_BOOTED "/dev/shmem/aanav.boot"        /* this start of the unit has been counted */
#define AANAV_LOG "/dev/shmem/aanav.log"
#define AANAV_STATUS "/dev/shmem/aanav.status"
#define AANAV_VIEW "/dev/shmem/aanav.view"          /* "night width height fps kick show": what the CarPlay library asks the phone for (nightfix/night.c) */
#define AANAV_OFFER "/dev/shmem/aanav.offer"        /* the same numbers as they were last given to the phone */
#define AANAV_SKIPPED "/dev/shmem/aanav.skipped"    /* "count reason bytes", 8 hex digits each: phone pictures the CarPlay library had to leave out */
#define AANAV_CAP "/dev/shmem/aanav.cap"            /* one digit: the largest picture this unit keeps up with, as an index of view_sizes */
#define AANAV_NEON "/dev/shmem/aanav.neon"          /* n = a fault happened while NEON was in use, plain C from then on */
#define AANAV_FAULT "/dev/shmem/aanav.fault"        /* what a fault of the bridge left behind */
#define AANAV_FAULT_EXIT 99
#define AANAV_AGAIN_EXIT 98                         /* the worker could not go on, a new one can */
#define AANAV_HANG_S 15u                            /* the worker's main loop has to come round within this time */
#define AANAV_MAX_FAULTS 8                          /* in quick succession, then a pause of a minute */
#define AANAV_STATUS_CP "/dev/shmem/aanav.cp.status"
#define AANAV_MAX_UNCONFIRMED 3                     /* the 4th unconfirmed start in a row runs without the mod */
#define AANAV_MAX_STARTS 4                          /* starts of one program in quick succession */
#define AANAV_STEADY_S 600u                         /* a program that ran this long does not count towards that */
#define AANAV_CONFIRM_MS 120000u

/* Picture memory shared by the bridge (writer) and the feed in the NavigationServer (reader). */
#define AANAV_PIC_PATH "/dev/shmem/aanav.pic"
#define AANAV_PIC_MAGIC 0x50564e41u
#define AANAV_PIC_VERSION 2u
#define AANAV_W 800u
#define AANAV_H_ 480u
#define AANAV_BYTES (AANAV_W * AANAV_H_ * 3u / 2u)
#define AANAV_FRESH_MS 8000u      /* the bridge clears alive_ms itself when the map ends; this is only for a bridge that died or hangs */
/* Both sides stamp times with the same clock but read it at their own moment, so "then" can be a little later than "now". That still
 * counts as just happened; as plain unsigned numbers it looked like 49 days ago and made the map drop out for a moment. */
static inline int aanav_recent(uint32_t now, uint32_t then, uint32_t span) { return then && (int32_t)(now - then) < (int32_t)span; }
struct aanav_pic {
    volatile uint32_t magic, version, width, height;
    volatile uint32_t ready;          /* 0 none, else index + 1 */
    volatile uint32_t alive_ms;       /* monotonic ms, renewed while the phone's map is on; 0 = off */
    volatile uint32_t published;
    volatile uint32_t seq[3];         /* odd while the buffer is written */
    volatile uint32_t reading;        /* written by the reader: index + 1 of the picture it holds; the writer never touches that one */
    volatile uint32_t limit_kbit;     /* written by the bridge: how much the encoder may produce with phone pictures, 0 = no limit */
    /* counters of the reader */
    volatile uint32_t encode_ms, encode_calls, put, pass_off, pass_geometry, torn, first_bytes, reader_pid, hook_step, hook_errno;
    volatile uint32_t out_frames, out_bytes, out_max, held;   /* encoder output, and new pictures that had to wait for the limit */
    volatile uint32_t unfinished;     /* pictures whose thread never came back from the factory encoder */
    volatile uint32_t cp_generation;  /* zero outside a live CarPlay map */
    uint8_t pad[4096 - 28 * 4];
    uint8_t nv12[3][AANAV_BYTES];
};
_Static_assert(__builtin_offsetof(struct aanav_pic, nv12) == 4096, "header is one page");
#endif
