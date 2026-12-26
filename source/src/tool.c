/* aanav-tool: everything that changes files on the unit.
 *   aanav-tool <card>              does what <card>/ACTION.txt says (INSTALL, DETECT, RESTORE, ON, OFF, SET, NAVIGNORE, LOG), answers in RESULT.txt
 *   aanav-tool <card> log          copies the logs to the card for one hour
 *   aanav-tool menu <command ...>  the same work, asked for in the green menu; answers on the screen
 * Rules: every file is written next to its destination, read back by SHA-256 and only then renamed over it. No factory file is replaced
 * before a verified copy of it lies on the unit AND on the card. A start file (runHMI.sh) is only ever exchanged between two known
 * versions with the same length and CRC32, because the unit checks both. */
#include "q.h"
#include "aanav.h"
#include "set.h"
#include "sha.h"
#include "keep.h"
#include "payload.h"    /* generated: sizes and SHA-256 of the payload */
#include "encode.h"
#include "sha1.h"
#include "factory.h"    /* the known versions */
#include "hmi_delta.h"  /* what NavIgnore changes in runHMI.sh of P0879D */

#define APPS "/extbin/apps"
#define BIN APPS "/bin"
#define CODEC_DIR BIN "/.aa-live-permanent-r1"
#define CONF APPS "/mst2-projection.conf"
#define HMI_SH APPS "/hmi/HMI/runHMI.sh"
#define HMI_BAK HMI_SH ".bak"                   /* left by the well-known NavIgnore patch for the card */
#define HMI_JAR APPS "/hmi/HMI/jar/NavActiveIgnore.jar"
#define HMI_SAVED AANAV_ROOT "/orig/runHMI.sh"
#define HMI_NEW AANAV_ROOT "/runHMI.navignore"
#define JAR_NEW AANAV_ROOT "/navignore.jar"
#define TOOL AANAV_ROOT "/aanav-tool"
#define LOCK "/dev/shmem/aanav.lock"
#define ASKED "/dev/shmem/aanav.restore"
#define TOOL_LOG "/dev/shmem/aanav.tool.log"
#define COUNT(a) (sizeof(a) / sizeof *(a))
typedef void (*handler)(int);
handler signal(int, handler);

static const char *card;                        /* 0 in the green menu */
static int out = -1, screen;
static char pathbuf[4][256];
static uint8_t block[32768];

static void say(const char *f, ...)
{
    char line[400];
    va_list a;
    int n, t;
    va_start(a, f); n = vsnprintf(line, sizeof line - 2, f, a); va_end(a);
    if (n < 0) return;
    if (n > (int)sizeof line - 3) n = (int)sizeof line - 3;
    if (screen) { line[n] = '\n'; (void)write(1, line, (size_t)n + 1u); }
    line[n++] = '\r'; line[n++] = '\n';
    if (out >= 0) (void)write(out, line, (size_t)n);
    if (screen && (t = open(TOOL_LOG, O_WRONLY | O_CREAT | O_APPEND, 0666)) >= 0) { (void)write(t, line, (size_t)n); close(t); }
}
static const char *under(const char *dir, const char *name) { static int k; char *p = pathbuf[k = (k + 1) & 3]; snprintf(p, sizeof pathbuf[0], "%s/%s", dir, name); return p; }
static const char *on_card(const char *name) { return under(card, name); }

/* size and SHA-256 of a file; 0 = done, -1 = not there or not readable */
static int measure(const char *path, uint32_t *size, char hex[65], uint32_t stop)
{
    struct sha s; uint32_t total = 0; int f, n;
    if ((f = open(path, O_RDONLY)) < 0) return -1;
    sha_init(&s);
    while ((n = read(f, block, sizeof block)) > 0) { sha_add(&s, block, (size_t)n); total += (uint32_t)n; if (total > stop) break; }
    close(f);
    if (n < 0) return -1;
    sha_end(&s, hex);
    *size = total;
    return 0;
}
/* 1 = exactly this file, 0 = another one, -1 = not there or not readable */
static int is(const char *path, const struct pinned *want)
{
    uint32_t size; char hex[65]; int f; long end;
    if ((f = open(path, O_RDONLY)) < 0) return -1;
    end = lseek(f, 0, SEEK_END);
    close(f);
    if (!want->size || (end >= 0 && (uint32_t)end != want->size)) return 0;
    if (measure(path, &size, hex, want->size)) return -1;
    return size == want->size && !strcmp(hex, want->sha);
}

/* the new file lies complete under <to>.new: check and rename */
static int settle(int f, int ok, const char *tmp, const char *to, const struct pinned *want, unsigned mode)
{
    if (fsync(f) && ok) { ok = 0; say("ERROR: fsync %s (%d)", to, q_errno); }
    if (close(f)) ok = 0;
    if (ok && mode && chmod(tmp, mode)) { ok = 0; say("ERROR: permissions %s (%d)", to, q_errno); }
    if (ok && want && is(tmp, want) != 1) { ok = 0; say("ERROR: wrong checksum after copying: %s", to); }
    if (ok && rename(tmp, to)) { ok = 0; say("ERROR: rename %s (%d)", to, q_errno); }
    if (!ok) { (void)unlink(tmp); return -1; }
    sync();
    return 0;
}
static int copy(const char *from, const char *to, const struct pinned *want, unsigned mode)
{
    char tmp[256];
    int a, b, n, ok = 1;
    snprintf(tmp, sizeof tmp, "%s.new", to);
    (void)unlink(tmp);
    if ((a = open(from, O_RDONLY)) < 0) { say("ERROR: cannot read %s (%d)", from, q_errno); return -1; }
    if ((b = open(tmp, O_WRONLY | O_CREAT | O_EXCL, 0777)) < 0) { say("ERROR: cannot write %s (%d)", tmp, q_errno); close(a); return -1; }
    while (ok && (n = read(a, block, sizeof block)) > 0) if (write(b, block, (size_t)n) != n) ok = 0;
    if (!ok || n < 0) { ok = 0; say("ERROR: copying was interrupted %s (%d)", to, q_errno); }
    close(a);
    return settle(b, ok, tmp, to, want, mode);
}
static int put_text(const char *to, const char *text, int size, unsigned mode)
{
    char tmp[256];
    int b;
    snprintf(tmp, sizeof tmp, "%s.new", to);
    (void)unlink(tmp);
    if (size < 0 || (b = open(tmp, O_WRONLY | O_CREAT | O_EXCL, 0666)) < 0) { say("ERROR: cannot write %s (%d)", to, q_errno); return -1; }
    return settle(b, write(b, text, (size_t)size) == size, tmp, to, 0, mode);
}

/* FAT cannot rename over an existing file on every version, so on the card the old one goes first; the source still exists then */
static int copy_to_card(const char *from, const char *to, const struct pinned *want)
{
    if (is(to, want) == 1) return 0;
    (void)unlink(to);
    return copy(from, to, want, 0);
}

#include "detect.h"

static int make_dir(const char *p) { if (!mkdir(p, 0777) || q_errno == EEXIST) return 0; say("ERROR: cannot create %s (%d)", p, q_errno); return -1; }

/* the three factory programs, in the order in which they are switched; and what the mod adds */
static const struct program { const char *name, *live, *saved, *file; const struct pinned *stock, *launch; } programs[] = {
    {"AndroidAuto", BIN "/AndroidAuto", AANAV_ORIG_AA, "aanav/launch-aa", &stock_aa, &launch_aa},
    {"CarPlay", BIN "/CarPlay", AANAV_ORIG_CP, "aanav/launch-cp", &stock_cp, &launch_cp},
    {"NavigationServer", BIN "/NavigationServer", AANAV_ORIG_NAV, "aanav/launch-nav", &stock_nav, &launch_nav}};
static struct { const char *file, *to; const struct pinned *pin; unsigned mode; } items[] = {     /* probe.so: see choose() */
    {"aanav/libaanav_feed.so", AANAV_FEED, &feed, 0777}, {"aanav/probe.so", AANAV_PROBE, &probe, 0777}, {"aanav/libcp111-hooks.so", AANAV_CPLIB, &cplib, 0777},
    {"aanav/aanav-bridge", AANAV_BRIDGE, &bridge, 0777}, {"aanav/menu.sh", AANAV_MENU, &menu, 0777},
    {0, HMI_NEW, &hmi_patched, 0777}, {0, JAR_NEW, &jar, 0777},     /* 0: made from the unit's own file; looked for by jar_source() */
    {"aanav/AANAV.esd", APPS "/GEM/AANAV.esd", &esd, 0777}, {"aanav/AANAV.esd", APPS "/GEM_PROD/AANAV.esd", &esd, 0777}};
/* What this version of the unit cannot have: the Android Auto part needs the libautoreceiver it was made for, NavIgnore a known HMI. */
static int no_program(unsigned i) { return programs[i].stock == &stock_aa && !unit.aa; }
/* Android Auto of P0883D has another libautoreceiver and needs the capture library made for it. */
static void choose(void)
{
    unsigned i;
    for (i = 0; i < COUNT(items); ++i) if (items[i].pin == &probe && unit.aa == GAL_0883) { items[i].file = "aanav/probe-0883.so"; items[i].pin = &probe_0883; }
}
static int no_item(unsigned i) { return !unit.ignore && (items[i].pin == &hmi_patched || items[i].pin == &jar); }
/* small files of the factory that the NavigationServer looks for beside itself */
static const char *const beside[] = {"CTracer.conf", "mapprefs.xml"};
static const struct { const char *path, *name; const struct pinned *pin; } libraries[] = {   /* what the CarPlay library was made for; it checks them itself as well */
    {APPS "/lib/libAirPlay.so", "libAirPlay.so", &stock_airplay}, {APPS "/lib/libAirPlaySupport.so", "libAirPlaySupport.so", &stock_airplay_support}};

/* 1 = the copies beside the NavigationServer are the unit's own files (or the unit has none) */
static int beside_ok(void)
{
    struct pinned want; char hex[65]; unsigned i;
    want.sha = hex;
    for (i = 0; i < COUNT(beside); ++i) if (!measure(under(BIN, beside[i]), &want.size, hex, 1u << 20) && is(under(AANAV_ROOT, beside[i]), &want) != 1) return 0;
    return 1;
}
static int beside_put(void)
{
    struct pinned want; char hex[65]; unsigned i;
    want.sha = hex;
    for (i = 0; i < COUNT(beside); ++i) if (!measure(under(BIN, beside[i]), &want.size, hex, 1u << 20) && is(under(AANAV_ROOT, beside[i]), &want) != 1
        && copy(under(BIN, beside[i]), under(AANAV_ROOT, beside[i]), &want, 0777)) return -1;
    return 0;
}

static int installed(void)
{
    unsigned i;
    if (!beside_ok()) return 0;
    for (i = 0; i < COUNT(programs); ++i) if (!no_program(i) && (is(programs[i].live, programs[i].launch) != 1 || is(programs[i].saved, programs[i].stock) != 1)) return 0;
    for (i = 0; i < COUNT(items); ++i) if (!no_item(i) && is(items[i].to, items[i].pin) != 1) return 0;
    return q_exists(TOOL) && q_exists(CONF);
}

/* where a verified original can be taken from: the unit first, then any card */
static const char *original(const char *saved, const char *name, const struct pinned *stock)
{
    static const char *const cards[] = {"/sdc1/BACKUP", "/sdc0/BACKUP"};
    unsigned i;
    if (is(saved, stock) == 1) return saved;
    if (!strcmp(saved, AANAV_ORIG_NAV) && is(AANAV_OLD_NAV, stock) == 1) return AANAV_OLD_NAV;
    for (i = 0; i < COUNT(cards); ++i) { const char *p = under(cards[i], name); if (is(p, stock) == 1) return p; }
    return 0;
}

static int back(const struct program *p)
{
    const char *from;
    if (is(p->live, p->stock) == 1) { say("%s: is the original", p->name); return 0; }
    if (!(from = original(p->saved, p->name, p->stock))) { say("ERROR: the original %s is missing on the unit; insert the card with the BACKUP folder", p->name); return -1; }
    if (copy(from, p->live, p->stock, 0777)) return -1;
    say("%s: original put back and verified", p->name);
    return 0;
}

/* ---- NavIgnore: the start file of the HMI and one jar ---- */
enum { HMI_OTHER, HMI_STOCK, HMI_PATCHED };
static int hmi_state(void)
{
    if (is(HMI_SH, &stock_hmi) == 1) return HMI_STOCK;
    return is(HMI_SH, &hmi_patched) == 1 ? HMI_PATCHED : HMI_OTHER;
}
static const char *hmi_original(void) { const char *p = original(HMI_SAVED, "runHMI.sh", &stock_hmi); return p ? p : is(HMI_BAK, &stock_hmi) == 1 ? HMI_BAK : 0; }

/* the saved factory start file, from wherever it still exists; -1 = nowhere */
static int hmi_save(int state)
{
    const char *from = state == HMI_STOCK ? HMI_SH : hmi_original();
    if (is(HMI_SAVED, &stock_hmi) == 1) return 0;
    return from ? copy(from, HMI_SAVED, &stock_hmi, 0777) : -1;
}
/* the start file with NavIgnore is made from the unit's own one, so that no factory file has to be on the card */
static int hmi_make(int state)
{
    char tmp[256];
    unsigned i, at = 0;
    int f;
    if (is(HMI_NEW, &hmi_patched) == 1) return 0;
    if (state == HMI_PATCHED) return copy(HMI_SH, HMI_NEW, &hmi_patched, 0777);
    if (!hmi_size) { say("ERROR: no original runHMI.sh to start from"); return -1; }
    if (unit.row && unit.row->hmi_ignore.size) for (i = 0; i < COUNT(hmi_delta); ++i) {
        int x = hmi_delta[i][0], length = hmi_delta[i][1];
        if (at + (unsigned)length > sizeof hmi_now || (x >= 0 && x + length > (int)hmi_size)) return -1;
        memcpy(hmi_now + at, x >= 0 ? hmi_was + x : hmi_added - 1 - x, (size_t)length);
        at += (unsigned)length;
    } else { if (hmi_build()) { say("ERROR: runHMI.sh does not look as expected"); return -1; } at = hmi_size; }
    snprintf(tmp, sizeof tmp, "%s.new", HMI_NEW);
    (void)unlink(tmp);
    if ((f = open(tmp, O_WRONLY | O_CREAT | O_EXCL, 0777)) < 0) { say("ERROR: cannot write %s (%d)", tmp, q_errno); return -1; }
    return settle(f, write(f, hmi_now, at) == (int)at, tmp, HMI_NEW, &hmi_patched, 0777);
}
/* NavIgnore's jar is not part of this project: the user puts it on the card, under its usual name or that of its package; or it is
 * on the unit already */
static const char *jar_source(int *other)
{
    static const char *const names[] = {"aanav/navignore.jar", "aanav/navignore_vw.jar", "navignore_vw.jar", "navignore.jar", "patch/java/navignore_vw.jar"}, *const here[] = {JAR_NEW, HMI_JAR};
    unsigned i;
    int seen;
    for (i = 0, *other = 0; card && i < COUNT(names); ++i) if ((seen = is(on_card(names[i]), &jar)) == 1) return names[i]; else if (!seen) *other = 1;
    for (i = 0; i < COUNT(here); ++i) if (is(here[i], &jar) == 1) return here[i];
    return 0;
}
static int navignore_on(void)
{
    int state = hmi_state();
    if (!unit.ignore) { say("NavIgnore is not available for this software version (HMI %s).", unit.hmi[0] ? unit.hmi : "unknown"); return -1; }
    if (state == HMI_OTHER) { say("ERROR: runHMI.sh is not a known version, I leave it alone"); return -1; }
    if (is(JAR_NEW, &jar) != 1 || is(HMI_NEW, &hmi_patched) != 1) { say("ERROR: the NavIgnore files are missing, install again from the card"); return -1; }
    if (is(HMI_JAR, &jar) != 1 && copy(JAR_NEW, HMI_JAR, &jar, 0777)) return -1;    /* first the jar, then the file that names it */
    if (state == HMI_PATCHED) return 0;
    if (hmi_save(state)) { say("ERROR: the original runHMI.sh could not be saved, I leave it alone"); return -1; }
    return copy(HMI_NEW, HMI_SH, &hmi_patched, 0777);
}
static int navignore_off(void)
{
    int state = hmi_state();
    const char *from;
    if (state == HMI_OTHER) { say("WARNING: runHMI.sh was changed by something else, I leave it alone"); return 1; }
    if (state == HMI_PATCHED) {
        if (!(from = hmi_original())) { say("WARNING: no original runHMI.sh found anywhere; NavIgnore stays"); return 1; }
        if (copy(from, HMI_SH, &stock_hmi, 0777)) return -1;
    }
    if (is(HMI_JAR, &jar) == 1) (void)unlink(HMI_JAR);
    return 0;
}

/* ---- settings ---- */
static int write_settings(const struct settings *s)
{
    char t[1600];
    if (put_text(AANAV_SET, t, set_text(s, t, sizeof t), 0644)) return -1;
    return put_text(CONF, t, set_projection(s, t, sizeof t), 0644);     /* the capture libraries refuse a file others could write */
}
static int set(const char *key, const char *value)
{
    struct settings s;
    set_load(&s);
    if (!strcmp(key, "navignore") || set_change(&s, key, value)) { say("Unknown setting: %s %s", key, value); return -1; }
    if (write_settings(&s)) return -1;
    say("Saved: %s", set_label(&s, key));
    if (!strcmp(key, "limit")) say("Takes effect within a few seconds.");
    else say("Takes effect the next time the phone is connected.");
    if (s.scene == 2 && (!strcmp(key, "layout") || !strcmp(key, "speed") || !strcmp(key, "scene")))
        say("In the 'compatibility' view the position of the directions and the speed limit cannot be chosen.");
    return 0;
}
static int navignore(const char *word)
{
    struct settings s;
    int on = !strcmp(word, "on");
    if (!on && strcmp(word, "off")) return -1;
    set_load(&s);
    if (on ? navignore_on() : navignore_off() != 0) return -1;
    s.navignore = on;
    if (write_settings(&s)) return -1;
    say("NavIgnore is %s. Restart the unit.", on ? "ON" : "OFF");
    return 0;
}

/* ---- backup on the card ---- */
static int list = -1;
static int backup_one(const char *from, const char *name, const struct pinned *must)
{
    struct pinned seen; char hex[65], line[256], to[256]; int n;
    if (measure(from, &seen.size, hex, 64u << 20)) return -1;
    seen.sha = hex;
    if (must && (seen.size != must->size || strcmp(hex, must->sha))) return -1;
    snprintf(to, sizeof to, "%s/BACKUP/%s", card, name);
    if (!must && q_exists(to)) return 0;        /* the first copy is the one from before the mod */
    if (copy_to_card(from, to, &seen)) return -1;
    n = snprintf(line, sizeof line, "%s\r\n  from %s, %u bytes\r\n  sha256 %s\r\n", name, from, (unsigned)seen.size, hex);
    if (list >= 0 && n > 0 && n < (int)sizeof line) (void)write(list, line, (size_t)n);
    return 0;
}
static int backup(void)
{
    const char *hmi;
    unsigned i;
    int bad = 0;
    if (make_dir(on_card("BACKUP"))) return -1;
    list = open(on_card("BACKUP/LIST.txt"), O_WRONLY | O_CREAT | O_TRUNC, 0666);
    for (i = 0; i < COUNT(programs); ++i) if (!no_program(i)) {
        const char *from = is(programs[i].live, programs[i].stock) == 1 ? programs[i].live : original(programs[i].saved, programs[i].name, programs[i].stock);
        if (!from || backup_one(from, programs[i].name, programs[i].stock)) { say("ERROR: %s could not be saved to the card", programs[i].name); bad = -1; }
    }
    hmi = hmi_state() == HMI_STOCK ? HMI_SH : hmi_original();
    if (!hmi) say("Note: NavIgnore was already on the unit without a copy of the original; nothing to save for runHMI.sh");
    else if (backup_one(hmi, "runHMI.sh", &stock_hmi)) { say("ERROR: runHMI.sh could not be saved to the card"); bad = -1; }
    if (q_exists(HMI_JAR) && is(HMI_JAR, &jar) != 1 && backup_one(HMI_JAR, "NavActiveIgnore.jar", 0)) bad = -1;
    if (list >= 0) { (void)fsync(list); close(list); list = -1; }
    return bad;
}

/* ---- install and restore ---- */
static int rearm(void)
{
    if (q_put(AANAV_JOURNAL, "0", 1) || q_first(AANAV_JOURNAL) != '0') { say("ERROR: /persistence cannot be written (%d); without the restart protection the mod is not switched on", q_errno); return -1; }
    (void)unlink(AANAV_OFF_FLASH);
    return 0;
}

/* ---- which unit is this? ---- */
static const char *unit_name(void) { return unit.row ? unit.row->name : unit.variant; }
/* 0 = the mod fits; otherwise the reasons have been said */
static int fits(void)
{
    unsigned i;
    int bad = 0;
    if (unit.why[0]) { say("REFUSED: %s", unit.why); bad = -1; }
    for (i = 0; i < COUNT(libraries) && unit.seen_nav; ++i) if (is(libraries[i].path, libraries[i].pin) != 1) { say("REFUSED: %s is another version than the one this mod knows", libraries[i].name); bad = -1; }
    if (unit.row && is(GAL, &stock_gal[unit.row->gal]) != 1) { say("REFUSED: libautoreceiver.so.1 is not the factory file of %s", unit_name()); bad = -1; }
    return bad;
}
static void parts(void)
{
    if (!unit.row) say("  recognised by itself, never tried in a car");
    else if (!unit.row->driven) say("  compared with the firmware file by file, not yet tried in a car");
    say("  picture function of the NavigationServer: %s0x%x", unit.places == 1u ? "" : "NOT FOUND, ", (unsigned)unit.encode);
    say("  CarPlay map: yes, Android Auto map: %s, NavIgnore: %s", unit.aa ? "yes" : "no, another libautoreceiver", unit.ignore ? "yes" : "no, unknown HMI version");
}
/* UNIT.txt on the card: all that is needed to add a version. Only names, sizes and checksums, nothing personal. */
static void report(void)
{
    static const char *const files[] = {"bin/NavigationServer", "bin/CarPlay", "bin/AndroidAuto", "hmi/HMI/runHMI.sh", "lib/libAirPlay.so", "lib/libAirPlaySupport.so", "lib/libautoreceiver.so.1",
        "bin/ClusterServices", "bin/Most", "bin/MostCanRouter", "bin/vwjxe.ifs", "cfg/platform_restart.cfg"};
    const struct pinned *const pins[4] = {&stock_nav, &stock_cp, &stock_aa, &stock_hmi};
    char hex[65];
    uint32_t size;
    unsigned i;
    int keep = out;
    if ((out = open(on_card("UNIT.txt"), O_WRONLY | O_CREAT | O_TRUNC, 0666)) < 0) { out = keep; return; }
    say("AANAV " AANAV_VERSION ", this unit");
    say("known as: %s", unit.row ? unit.row->name : "not in the list");
    say("software: %s", unit.variant);
    say("HMI: %s", unit.hmi[0] ? unit.hmi : "unknown");
    if (!fits()) parts();
    say("picture function: found %u times, 0x%x", unit.places, (unsigned)unit.encode);
    for (i = 0; i < 4u; ++i) if (pins[i]->size) say("original %s: %u %s", files[i], (unsigned)pins[i]->size, pins[i]->sha); else say("original %s: not found", files[i]);
    for (i = 0; i < COUNT(files); ++i) if (!measure(under(APPS, files[i]), &size, hex, 64u << 20)) say("%s: %u %s", files[i], (unsigned)size, hex); else say("%s: not there", files[i]);
    (void)fsync(out); close(out);
    out = keep;
}
static int unit_info(void)
{
    say("AANAV " AANAV_VERSION);
    say("Unit: %s", unit_name());
    say("  %s, HMI %s", unit.variant, unit.hmi[0] ? unit.hmi : "unknown");
    if (fits()) return -1;
    parts();
    if (card) say(unit.row ? "The mod fits. To install write INSTALL into ACTION.txt." : "The mod seems to fit. To install it on this untested version write INSTALL AUTO into ACTION.txt.");
    return 0;
}

static int install(int untested)
{
    struct settings s;
    struct pinned self;
    char hex[65];
    unsigned i;
    int hmi = hmi_state(), changed = 0, bad = 0, other = 0;
    const char *ignore = unit.ignore ? jar_source(&other) : 0;
    say("Unit: %s", unit_name());
    if (fits()) { say("  UNIT.txt on the card describes this unit; with it the version can be added."); return -1; }
    parts();
    if (!unit.row && !untested) {
        say("REFUSED: this version was recognised by itself and has never been tried.");
        say("  If you want to try it, write INSTALL AUTO into ACTION.txt. The originals are saved first,");
        say("  and after three starts shorter than 2 minutes the mod switches itself off.");
        return -1;
    }
    for (i = 0; i < COUNT(programs); ++i) if (is(on_card(programs[i].file), programs[i].launch) != 1) { say("REFUSED: missing or damaged file on the card: %s", programs[i].file); return -1; }
    for (i = 0; i < COUNT(items); ++i) if (items[i].file && is(on_card(items[i].file), items[i].pin) != 1) { say("REFUSED: missing or damaged file on the card: %s", items[i].file); return -1; }
    if (unit.ignore && !ignore) {
        say(other ? "REFUSED: navignore_vw.jar on the card is another version" : "REFUSED: navignore_vw.jar is missing");
        say("  Copy navignore_vw.jar (%u bytes) into the folder aanav on the card, see README.txt", (unsigned)jar.size);
        return -1;
    }
    if (measure(on_card("aanav/aanav-tool"), &self.size, hex, 1u << 20)) { say("REFUSED: aanav-tool cannot be read from the card"); return -1; }
    self.sha = hex;
    if (q_exists("/extbin/mst2-delphi-nav-state") || q_exists(APPS "/mst2-eu-carplay-maps")) { say("REFUSED: another cluster map mod is installed; uninstall it first"); return -1; }
    for (i = 0; i < COUNT(programs); ++i)
        if (!no_program(i) && is(programs[i].live, programs[i].stock) != 1 && !original(programs[i].saved, programs[i].name, programs[i].stock)) { say("REFUSED: %s is not the factory file of this version", programs[i].name); return -1; }
    if (hmi == HMI_OTHER) {
        say("REFUSED: runHMI.sh is neither the factory file nor the one with NavIgnore");
        if (!hmi_size) say("  Its original was not found on the unit or in BACKUP on the card. Put the original back first.");
        return -1;
    }
    say("Unit check: OK%s", hmi == HMI_PATCHED ? " (NavIgnore was already installed)" : "");

    if (rearm()) { say("REFUSED: no installation without the restart protection"); return -1; }
    if (backup()) { say("REFUSED: without a complete backup on the card nothing is changed (card full or write protected?)"); return -1; }
    say("Backup on the card: folder BACKUP, verified");
    if (make_dir(AANAV_ROOT) || make_dir(AANAV_ROOT "/orig") || make_dir(CODEC_DIR)) return -1;
    for (i = 0; i < COUNT(programs); ++i) if (!no_program(i) && is(programs[i].saved, programs[i].stock) != 1) {
        const char *from = is(programs[i].live, programs[i].stock) == 1 ? programs[i].live : original(programs[i].saved, programs[i].name, programs[i].stock);
        if (!from || copy(from, programs[i].saved, programs[i].stock, 0777)) return -1;
    }
    if (beside_put()) return -1;
    if (hmi_save(hmi) && hmi == HMI_STOCK) return -1;
    say("Backup on the unit: verified");

    if (is(TOOL, &self) != 1 && copy(on_card("aanav/aanav-tool"), TOOL, &self, 0777)) return -1;
    for (i = 0; i < COUNT(items); ++i) if (!no_item(i) && is(items[i].to, items[i].pin) != 1) {
        changed = 1;
        if (items[i].pin == &hmi_patched ? hmi_make(hmi) : copy(items[i].file ? on_card(items[i].file) : *ignore == '/' ? ignore : on_card(ignore), items[i].to, items[i].pin, items[i].mode)) return -1;
    }
    set_load(&s);
    s.navignore = unit.ignore;
    if (write_settings(&s)) return -1;

    if (unit.ignore && navignore_on()) bad = -1;
    for (i = 0; !bad && i < COUNT(programs); ++i) if (!no_program(i) && is(programs[i].live, programs[i].launch) != 1) { changed = 1; if (copy(on_card(programs[i].file), programs[i].live, programs[i].launch, 0777)) bad = -1; }
    if (!bad && (!installed() || (unit.ignore && (hmi_state() != HMI_PATCHED || is(HMI_JAR, &jar) != 1)))) { say("ERROR: the final check failed"); bad = -1; }
    if (bad) {
        say("Putting the originals back...");
        for (bad = 0, i = 0; i < COUNT(programs); ++i) if (!no_program(i)) bad |= back(&programs[i]);
        if (hmi == HMI_STOCK) bad |= navignore_off();
        if (bad) say("WARNING: not everything could be put back, run RESTORE");
        return -1;
    }
    if (q_exists(AANAV_OLD_NAV)) { (void)unlink(AANAV_OLD_NAV); say("Factory navigation: moved to the correct place (mistake of 0.1 - 0.3)"); }
    say(unit.ignore ? "NavIgnore: installed" : "NavIgnore: left out, this HMI version is not known");
    say("Cluster map and green menu: installed");
    say(changed || hmi == HMI_STOCK ? "INSTALLATION SUCCESSFUL. Restart the unit with the same card in it." : "Was already installed; the restart protection was reset. INSTALLATION SUCCESSFUL.");
    return 0;
}

static int restore(void)
{
    static const char *const more[] = {TOOL, CONF, AANAV_SET, AANAV_OFF_FLASH, AANAV_JOURNAL, AANAV_HISTORY, AANAV_HISTORY_OLD};
    unsigned i;
    int bad = 0, hmi;
    for (i = COUNT(programs); i--;) if (!no_program(i)) bad |= back(&programs[i]);
    hmi = navignore_off();
    if (!hmi) say("runHMI.sh: is the original, NavIgnore removed");
    if (bad || hmi < 0) { say("RESTORE INCOMPLETE: nothing was deleted, try again"); return -1; }
    (void)q_put(AANAV_OFF_RAM, "restore\n", 0);
    if (!hmi && is(HMI_BAK, &stock_hmi) == 1) (void)unlink(HMI_BAK);
    for (i = 0; i < COUNT(items); ++i) if (unlink(items[i].to) && q_errno != ENOENT) say("Note: %s could not be deleted (%d)", items[i].to, q_errno);
    for (i = 0; i < COUNT(programs); ++i) (void)unlink(programs[i].saved);
    (void)unlink(AANAV_OLD_NAV);
    for (i = 0; i < COUNT(beside); ++i) (void)unlink(under(AANAV_ROOT, beside[i]));
    if (!hmi) (void)unlink(HMI_SAVED);
    for (i = 0; i < COUNT(more); ++i) (void)unlink(more[i]);
    (void)rmdir(CODEC_DIR); (void)rmdir(AANAV_ROOT "/orig"); (void)rmdir(AANAV_ROOT);
    sync();
    say("RESTORE SUCCESSFUL. Restart the unit.");
    return 0;
}

static int turn(int on)
{
    struct settings s;
    if (!q_exists(AANAV_ROOT "/orig/CarPlay")) { say("The mod is not installed."); return -1; }
    if (!on) {
        if (q_put(AANAV_OFF_FLASH, "1\n", 1)) { say("ERROR: cannot write (%d)", q_errno); return -1; }
        say("Mod OFF. The VW map returns to the cluster within a few seconds.");
        say("NavIgnore stays as it was (it has its own menu).");
        return 0;
    }
    if (rearm()) return -1;
    set_load(&s);
    if (s.navignore && navignore_on()) return -1;
    say("Mod ON. Restart the unit to make it work.");
    return 0;
}

/* The boot protection has tripped: the programs already run without the mod; take NavIgnore out as well. Not a user's wish, so the
 * setting stays and "ON" brings it back. */
static int trip(void)
{
    if (hmi_state() != HMI_PATCHED) return 0;
    say("Restart protection: removing NavIgnore, from the next start everything is as from the factory");
    return navignore_off() ? -1 : 0;
}

/* ---- what is going on ---- */
static int slurp(const char *p, char *t, int size) { int f = open(p, O_RDONLY), n; if (f < 0) return -1; n = read(f, t, (size_t)size - 1u); close(f); t[n > 0 ? n : 0] = 0; return n; }
/* the word behind " key=" */
static const char *word_of(const char *t, const char *key, char *w, unsigned size)
{
    size_t k = strlen(key);
    unsigned n = 0;
    for (; *t; ++t) if (*t == ' ' && !strncmp(t + 1, key, k) && t[1 + k] == '=') {
        for (t += k + 2u; *t && *t != ' ' && *t != '\n' && n + 1u < size; ++t) w[n++] = *t;
        break;
    }
    w[n] = 0;
    return n ? w : "-";
}
static void phone_line(const char *name, const char *path)
{
    static const char *const known[][2] = {{"no-phone", "no phone"}, {"no-map", "phone connected, no map"}, {"idle", "waiting for the VW map to be opened in the cluster"},
                                           {"waiting", "asking the phone for the map"}, {"map", "PHONE MAP in the cluster"}, {"off", "stopped"}};
    char t[1200], w[24], a[24], b[24], c[24];
    const char *state;
    unsigned i;
    if (slurp(path, t, sizeof t) <= 0) { say("%s: the program is not running", name); return; }
    state = word_of(t, "state", w, sizeof w);
    for (i = 0; i < COUNT(known); ++i) if (!strcmp(state, known[i][0])) state = known[i][1];
    say("%s: %s", name, state);
    say("  pictures received %s, shown %s, decoding %s ms", word_of(t, "published", a, sizeof a), word_of(t, "put", b, sizeof b), word_of(t, "dec_ms", c, sizeof c));
}
static int status(void)
{
    struct settings s;
    char t[1200], a[24], b[24];
    int c = q_first(AANAV_JOURNAL), hmi = hmi_state();
    set_load(&s);
    say("AANAV " AANAV_VERSION);
    if (!q_exists(AANAV_ROOT "/orig/CarPlay")) { say("The mod is not installed."); return 0; }
    if (q_exists(AANAV_OFF_FLASH)) say("Mod: OFF (menu)");
    else if (c == '0' + AANAV_MAX_UNCONFIRMED && q_exists(AANAV_OFF_RAM)) { say("Mod: OFF, restart protection (%d starts shorter than 2 minutes)", AANAV_MAX_UNCONFIRMED); say("  Choose 'Mod ON' to switch it on again."); }
    else if (q_exists(AANAV_OFF_RAM)) say("Mod: OFF until the next restart");
    else say("Mod: ON%s", c == '0' ? "" : " (this start is not confirmed yet)");
    say("Unit: %s", unit_name());
    say("NavIgnore: %s", !unit.ignore ? "not available for this version" : hmi == HMI_PATCHED ? "ON" : hmi == HMI_STOCK ? "OFF" : "unknown runHMI.sh");
    phone_line("CarPlay", AANAV_STATUS_CP);
    if (slurp(AANAV_STATUS_CP, t, sizeof t) > 0) {
        char asked[64];
        unsigned i = 0, k = 0, n = 0;
        say("  picture size received: %s", word_of(t, "size", a, sizeof a));
        if (slurp(AANAV_OFFER, asked, sizeof asked) > 0) {     /* "night width height ...": the two numbers in the middle */
            for (; asked[i] && k < 3u && n + 1u < sizeof b; ++i) { if (asked[i] == ' ') { if (++k == 2u) b[n++] = 'x'; } else if (k) b[n++] = asked[i]; }
            b[n] = 0;
            say("  picture size asked for: %s", b);
        } else say("  the phone has not been asked for anything yet");
    }
    phone_line("Android Auto", AANAV_STATUS);
    if (slurp(AANAV_STATUS_CP, t, sizeof t) > 0 || slurp(AANAV_STATUS, t, sizeof t) > 0) {
        say("VW map to the cluster: %s pictures since the start", word_of(t, "calls", a, sizeof a));
        say("Video traffic now: %s kbit/s, delayed pictures %s", word_of(t, "kbit", a, sizeof a), word_of(t, "held", b, sizeof b));
    }
    say("CarPlay: %s, directions %s, speed limit %s", set_label(&s, "scene"), set_label(&s, "layout"), set_label(&s, "speed"));
    say("CarPlay theme in the cluster: %s", set_label(&s, "theme"));
    say("CarPlay size in the cluster: %s", set_label(&s, "cpdpi"));
    { int c = q_first(AANAV_CAP) - '0'; if (c > s.cpdpi && c < VIEW_SIZES) { s.cpdpi = c; say("  the unit could not keep up, therefore now: %s", set_label(&s, "cpdpi")); } }
    say("Android Auto: turn card %s, %s dpi", set_label(&s, "card"), set_label(&s, "dpi"));
    say("Margins %s, video traffic limit %s", set_label(&s, "margin"), set_label(&s, "limit"));
    return 0;
}
static int check(void)
{
    unsigned i;
    int bad = 0;
    say("Unit: %s", unit_name());
    for (i = 0; i < COUNT(programs); ++i) {
        if (no_program(i)) { say("%s: left as it was, the mod has no part for this version", programs[i].name); continue; }
        int l = is(programs[i].live, programs[i].launch) == 1 ? 1 : is(programs[i].live, programs[i].stock) == 1 ? 2 : 0, s = is(programs[i].saved, programs[i].stock) == 1;
        say("%s: %s, copy of the original %s", programs[i].name, l == 1 ? "the mod's launcher" : l == 2 ? "the original" : "UNKNOWN", s ? "OK" : "MISSING");
        bad |= l != 1 || !s;
    }
    i = (unsigned)hmi_state();
    say("runHMI.sh: %s, copy of the original %s", i == HMI_PATCHED ? "with NavIgnore" : i == HMI_STOCK ? "the original" : "UNKNOWN", is(HMI_SAVED, &stock_hmi) == 1 ? "OK" : "MISSING");
    for (i = 0; i < COUNT(items); ++i) if (!no_item(i) && is(items[i].to, items[i].pin) != 1) { say("MISSING or damaged: %s", items[i].to); bad = 1; }
    if (!beside_ok()) { say("MISSING: the small files beside the NavigationServer"); bad = 1; }
    say(bad ? "Result: something is not in order, see above" : "Result: everything is in order");
    return 0;
}

/* ---- logs ---- */
static void append(const char *from, const char *to, int truncate)
{
    int a = open(from, O_RDONLY), b, n;
    if (a < 0) return;
    if ((b = open(to, O_WRONLY | O_CREAT | (truncate ? O_TRUNC : O_APPEND), 0666)) >= 0) {
        while ((n = read(a, block, sizeof block)) > 0) if (write(b, block, (size_t)n) != n) break;
        (void)fsync(b);
        close(b);
    }
    close(a);
}
/* source, name on the card, 1 = whole file again each time, 0 = appended; every n-th round */
static const struct { const char *from, *name; int whole, every; } logs[] = {
    {AANAV_STATUS_CP, "state-carplay.txt", 0, 1}, {AANAV_STATUS, "state-androidauto.txt", 0, 1}, {AANAV_LOG, "events.txt", 1, 1}, {AANAV_HISTORY, "history.txt", 1, 6}, {AANAV_HISTORY_OLD, "history-old.txt", 1, 6}, {TOOL_LOG, "menu.txt", 1, 6},
    {"/dev/shmem/cp111-runtime.status", "cp-start.txt", 0, 6}, {"/dev/shmem/cp111-flow.status", "cp-flow.txt", 0, 6}, {"/dev/shmem/cp111-media-diagnostic.txt", "cp-video.txt", 1, 6},
    {"/dev/shmem/cp111-fault-write.status", "cp-error.txt", 1, 6}, {AANAV_FAULT, "decoder-crash.txt", 1, 1}, {AANAV_OFFER, "cp-offered.txt", 0, 6}, {AANAV_VIEW, "cp-wanted.txt", 0, 6}, {"/dev/shmem/aa-permanent-native-source.status", "aa-probe.txt", 0, 6}};
static int new_dir(const char *root, char *dir, unsigned size)
{
    unsigned i;
    snprintf(dir, size, "%s/LOG", root);
    if (mkdir(dir, 0777) && q_errno != EEXIST) return -1;
    for (i = 1; i < 1000u; ++i) { snprintf(dir, size, "%s/LOG/start-%03u", root, i); if (!mkdir(dir, 0777)) return 0; if (q_errno != EEXIST) return -1; }
    return -1;
}
static void write_logs(const char *dir, unsigned round)
{
    char to[256];
    unsigned i;
    for (i = 0; i < COUNT(logs); ++i) if (!(round % (unsigned)logs[i].every)) { snprintf(to, sizeof to, "%s/%s", dir, logs[i].name); append(logs[i].from, to, logs[i].whole); }
    if (round) return;
    snprintf(to, sizeof to, "%s/journal.txt", dir); append(AANAV_JOURNAL, to, 1);
    snprintf(to, sizeof to, "%s/settings.txt", dir); append(AANAV_SET, to, 1);
}
static int log_run(void)
{
    char dir[200];
    unsigned k;
    if (new_dir(card, dir, sizeof dir)) return -1;
    for (k = 0; k < 1800u; ++k) {   /* one hour, every 2 s: after a restart of the unit the last lines count */
        write_logs(dir, k);
        q_sleep(2000);
        if (!q_exists(dir)) return 0;   /* card pulled */
    }
    return 0;
}
static int save_log(void)
{
    static const char *const cards[] = {"/sdc1", "/sdc0"};
    char dir[200];
    unsigned i;
    for (i = 0; i < COUNT(cards); ++i) if (q_exists(cards[i]) && !new_dir(cards[i], dir, sizeof dir)) {
        write_logs(dir, 0);
        sync();
        say("Log saved to the card: %s", dir + strlen(cards[i]) + 1u);
        return 0;
    }
    say("No SD card found that can be written to.");
    return -1;
}

/* one change at a time: the card and the green menu could ask at the same moment */
static int lock(void)
{
    char t[16];
    unsigned tries;
    int f, n, pid;
    for (tries = 0; tries < 150u; ++tries) {
        if ((f = open(LOCK, O_WRONLY | O_CREAT | O_EXCL, 0666)) >= 0) { n = snprintf(t, sizeof t, "%d", getpid()); (void)write(f, t, (size_t)n); close(f); return 0; }
        if (slurp(LOCK, t, sizeof t) > 0) { for (pid = 0, n = 0; t[n] >= '0' && t[n] <= '9'; ++n) pid = pid * 10 + (t[n] - '0'); if (pid > 1 && kill(pid, 0)) { (void)unlink(LOCK); continue; } }
        else if (tries > 50u) { (void)unlink(LOCK); continue; }
        q_sleep(100);
    }
    say("Another AANAV operation is running, try again.");
    return -1;
}

static int restore_asked(int second)
{
    char t[16];
    uint32_t then = 0, now = q_ms();
    int n;
    if (!second) {
        for (n = 0; n < (int)COUNT(programs); ++n) if (!no_program((unsigned)n) && is(programs[n].live, programs[n].stock) != 1 && !original(programs[n].saved, programs[n].name, programs[n].stock)) { say("The original %s is missing: insert the card with the BACKUP folder and try again", programs[n].name); return -1; }
        snprintf(t, sizeof t, "%u", (unsigned)now);
        if (q_put(ASKED, t, 0)) return -1;
        say("The originals exist and are intact.");
        say("Step 2 removes the cluster map, NavIgnore and this menu.");
        say("If you are sure, choose step 2 within the next 2 minutes.");
        return 0;
    }
    if (slurp(ASKED, t, sizeof t) > 0) for (n = 0; t[n] >= '0' && t[n] <= '9'; ++n) then = then * 10u + (uint32_t)(t[n] - '0');
    (void)unlink(ASKED);
    if (!then || now - then > 120000u) { say("Choose step 1 first."); return -1; }
    return restore();
}

/* the same words from the card and from the menu; 100 = unknown */
static int command(int n, char **w)
{
    if (n == 1 && !strcmp(w[0], "status")) return status();
    if (n == 1 && !strcmp(w[0], "check")) return check();
    if (n == 1 && !strcmp(w[0], "unit")) return unit_info();
    if (n == 1 && !strcmp(w[0], "savelog")) return save_log();
    if (n == 1 && !strcmp(w[0], "on")) return turn(1);
    if (n == 1 && !strcmp(w[0], "off")) return turn(0);
    if (n == 1 && !strcmp(w[0], "trip")) return trip();
    if (n == 1 && !strcmp(w[0], "restore1")) return restore_asked(0);
    if (n == 1 && !strcmp(w[0], "restore2")) return restore_asked(1);
    if (n == 3 && !strcmp(w[0], "set")) return set(w[1], w[2]);
    if (n == 2 && !strcmp(w[0], "navignore")) return navignore(w[1]);
    return 100;
}

int aanav_main(int argc, char **argv, char **env)
{
    char text[64] = "", *w[4];
    int f, n, i, rc;
    (void)env;
    if (argc < 2) return 2;
    (void)signal(1, (handler)1); (void)signal(13, (handler)1);      /* closing the menu must not stop a restore half way */
    if (!strcmp(argv[1], "menu")) {
        screen = 1;
        if (argc < 3 || argc > 6) return 2;
        if (lock()) return 1;
        detect(); choose();
        rc = command(argc - 2, argv + 2);
        (void)unlink(LOCK);
        if (rc == 100) say("Unknown command.");
        return rc ? 1 : 0;
    }
    card = argv[1];
    if (argc > 2 && !strcmp(argv[2], "log")) return log_run() ? 1 : 0;
    if (lock()) return 1;
    out = open(on_card("RESULT.txt"), O_WRONLY | O_CREAT | O_APPEND, 0666);
    if ((f = open(on_card("ACTION.txt"), O_RDONLY)) >= 0) { n = read(f, text, sizeof text - 1); text[n > 0 ? n : 0] = 0; close(f); }
    for (i = n = 0; text[i] && text[i] != '\r' && text[i] != '\n' && n < 4;) {    /* first line, small letters, words */
        while (text[i] == ' ' || text[i] == '\t') ++i;
        if (!text[i] || text[i] == '\r' || text[i] == '\n') break;
        for (w[n++] = text + i; (unsigned char)text[i] > ' '; ++i) if (text[i] >= 'A' && text[i] <= 'Z') text[i] = (char)(text[i] + 32);
        if (text[i] == ' ' || text[i] == '\t') text[i++] = 0;
    }
    text[i] = 0;
    detect(); choose();
    if ((n == 1 || (n == 2 && !strcmp(w[1], "auto"))) && !strcmp(w[0], "install")) {
        say("--- INSTALL, aanav " AANAV_VERSION);
        report();
        rc = install(n == 2);
        if (!rc) (void)q_put(on_card("ACTION.txt"), "LOG\r\n", 1); else say("NOT INSTALLED.");
    } else if (n == 1 && (!strcmp(w[0], "restore") || !strcmp(w[0], "uninstall"))) {
        say("--- RESTORE");
        rc = restore();
        if (!rc) (void)q_put(on_card("ACTION.txt"), "DONE\r\n", 1);
    } else if (n == 1 && !strcmp(w[0], "detect")) {
        say("--- DETECT, nothing is changed");
        report();
        rc = unit_info();
    } else if (n == 1 && !strcmp(w[0], "log")) { say("Start with the mod %s", installed() ? "installed" : "NOT INSTALLED or modified"); rc = 10; }
    else if (n == 1 && (!strcmp(w[0], "done") || !strcmp(w[0], "gata"))) rc = 0;
    else {
        say("--- %s %s %s", n ? w[0] : "(empty)", n > 1 ? w[1] : "", n > 2 ? w[2] : "");
        rc = n ? command(n, w) : 100;
        if (rc == 100) say("ACTION.txt: unknown command");
        else if (!rc) { (void)q_put(on_card("ACTION.txt"), "LOG\r\n", 1); say("Done."); }
    }
    (void)unlink(LOCK);
    if (out >= 0) { (void)fsync(out); close(out); }
    return rc == 10 ? 10 : rc ? 1 : 0;
}
