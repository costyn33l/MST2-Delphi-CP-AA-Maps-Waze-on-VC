/* Takes the place of one factory program and starts the untouched original with the mod's library, or, whenever anything is
 * doubtful, without it. PROGRAM 1: NavigationServer, 2: AndroidAuto, 3: CarPlay. */
#include "q.h"
#include "aanav.h"
#define KEEP_CREATE 1
#include "keep.h"
#if PROGRAM == 1
#define ORIGINAL AANAV_ORIG_NAV
#define LIBRARY AANAV_FEED
#define STARTS "/dev/shmem/aanav.nav.starts"
#define NAME "NavigationServer"
#elif PROGRAM == 3
#define ORIGINAL AANAV_ORIG_CP
#define LIBRARY AANAV_CPLIB
#define STARTS "/dev/shmem/aanav.cp.starts"
#define NAME "CarPlay"
#else
#define ORIGINAL AANAV_ORIG_AA
#define LIBRARY AANAV_PROBE
#define STARTS "/dev/shmem/aanav.aa.starts"
#define NAME "AndroidAuto"
#endif

int spawnve(int, const char *, char *const *, char *const *);
#define P_NOWAITO 3
static char **environment;

static void note(const char *what, int value)
{
    char line[120];
    int f, n = snprintf(line, sizeof line, "%u launch " NAME " %s %d\n", (unsigned)q_ms(), what, value);
    if (n <= 0 || n >= (int)sizeof line) return;
    keep_line(line);
    if ((f = open(AANAV_LOG, O_WRONLY | O_CREAT | O_APPEND, 0666)) < 0) return;
    (void)write(f, line, (size_t)n);
    close(f);
}

/* The unit has not come up properly several times in a row: besides running the originals, NavIgnore is taken out of the start of
 * the HMI again, so that the next start is the factory's. Does nothing when that has already been done. */
static void give_up(void)
{
    char *args[] = {(char *)"/bin/ksh", (char *)AANAV_MENU, (char *)"trip", 0};
    if (q_exists(AANAV_MENU) && spawnve(P_NOWAITO, args[0], args, environment) <= 0) note("trip not started, errno", q_errno);
}

static int allowed(void)
{
    char digit[24] = {0};
    int f, c = 0, tries;
    uint32_t then = 0, now;
    if (!q_absent(AANAV_OFF_FLASH) || !q_absent(AANAV_OFF_RAM)) return 0;
    if (q_exists("/sdc1/aanav-off") || q_exists("/sdc0/aanav-off")) { note("switched off by the card", 0); (void)q_put(AANAV_OFF_RAM, "card\n", 0); return 0; }
    if (!q_exists(LIBRARY)) { note("library missing", 0); return 0; }
    /* Starts of the unit in a row that nobody confirmed (the bridge confirms after two minutes). The first of the three programs
     * counts and decides; the others wait for its answer. */
    f = open(AANAV_BOOTED, O_WRONLY | O_CREAT | O_EXCL, 0666);
    if (f >= 0) {
        c = q_first(AANAV_JOURNAL);
        c = c >= '0' && c <= '9' ? c - '0' : 0;
        digit[0] = '1';
        keep_line("---- the unit starts ----\n");
        if (c >= AANAV_MAX_UNCONFIRMED) { digit[0] = '0'; note("too many unconfirmed starts, off", c); }
        else {
            char next[2] = {(char)('0' + c + 1), 0};
            if (q_put(AANAV_JOURNAL, next, 1) || q_first(AANAV_JOURNAL) != next[0]) { digit[0] = '0'; note("journal not writable, off", q_errno); }
        }
        if (digit[0] == '0') (void)q_put(AANAV_OFF_RAM, "journal\n", 0);
        if (write(f, digit, 1) != 1) digit[0] = '0';
        close(f);
        if (digit[0] == '0') { if (c >= AANAV_MAX_UNCONFIRMED) give_up(); return 0; }
    } else {
        for (tries = 0; tries < 100 && (c = q_first(AANAV_BOOTED)) != '0' && c != '1'; ++tries) q_sleep(20);
        if (c != '1') { note("no answer from the first program, plain original", c); return 0; }
    }
    /* starts of this program: how many, and the second of the last one. Whoever ran for two minutes has proved that it works. */
    c = 0; now = q_ms() / 1000u;
    if ((f = open(STARTS, O_RDONLY)) >= 0) {
        int n = read(f, digit, sizeof digit - 1u), i;
        close(f);
        if (n > 0 && digit[0] >= '0' && digit[0] <= '9') c = digit[0] - '0';
        for (i = 2; i < n && digit[i] >= '0' && digit[i] <= '9'; ++i) then = then * 10u + (uint32_t)(digit[i] - '0');
        if (c && now - then > AANAV_STEADY_S) c = 0;
    }
    if (c >= AANAV_MAX_STARTS) { note("too many starts, plain original", c); return 0; }
    (void)snprintf(digit, sizeof digit, "%d %u\n", c + 1, (unsigned)now);
    if (q_put(STARTS, digit, 0)) return 0;
    return 1;
}

#if PROGRAM != 1
/* one identity per start of the unit, shared by the capture libraries; the first program makes it */
static int boot_id(char id[18])
{
    int f, n, tries, i;
    for (tries = 0; tries < 30; ++tries) {
        if ((f = open(AANAV_BOOT_ID, O_RDONLY)) >= 0) {
            n = read(f, id, 18);
            close(f);
            if (n == 17 && id[16] == '\n') { id[16] = 0; return 1; }
        } else {
            struct qts t = {0, 0};
            uint32_t v[2];
            char made[17];
            (void)clock_gettime(CLOCK_MONOTONIC, &t);
            v[0] = (uint32_t)getpid() * 2654435761u ^ t.sec;
            v[1] = (uint32_t)t.nsec | 1u;
            for (i = 0; i < 16; ++i) made[i] = "0123456789abcdef"[v[i / 8] >> (28 - 4 * (i % 8)) & 15u];
            made[16] = '\n';
            if ((f = open(AANAV_BOOT_ID, O_WRONLY | O_CREAT | O_EXCL, 0600)) >= 0) { (void)write(f, made, 17); close(f); }
        }
        q_sleep(10);
    }
    return 0;
}
#endif

int aanav_main(int argc, char **argv, char **env)
{
    static char *next[400];
#if PROGRAM != 1
    static char id[18];
#endif
    unsigned n = 0, i;
    (void)argc;
    environment = env;
    for (n = 0; env[n]; ++n) if (n >= 380u || !strncmp(env[n], "LD_PRELOAD=", 11)) goto plain;
    if (!allowed()) goto plain;
    for (i = n = 0; env[i]; ++i) {
        if (!strncmp(env[i], "AA_PERMANENT", 12) || !strncmp(env[i], "AA_PASSTHROUGH=", 15) || !strncmp(env[i], "LD_BIND_NOW=", 12)) continue;
        next[n++] = env[i];
    }
#if PROGRAM != 1
    if (!boot_id(id)) { note("no boot identity, errno", q_errno); goto plain; }
#endif
#if PROGRAM == 2
    {
        static char boot[] = "AA_PERMANENT_BOOT_HEX=0000000000000000";
        for (i = 0; i < 16u; ++i) boot[22 + i] = id[i];
        /* left over from an Android Auto process that has ended: the capture library insists on creating them itself */
        (void)unlink("/dev/shmem/aa-permanent-input.ring");
        (void)unlink("/dev/shmem/aa-permanent-native-source.status");
        (void)unlink("/dev/shmem/aa-permanent-native-controller.status");
        (void)unlink("/dev/shmem/aa-r14-focus.page");
        next[n++] = "AA_PERMANENT=1";
        next[n++] = "AA_PASSTHROUGH=1";
        next[n++] = boot;
        next[n++] = "AA_PERMANENT_DISABLE=" AANAV_OFF_RAM;
        next[n++] = "LD_BIND_NOW=1";
    }
#elif PROGRAM == 3
    {
        static char pid[16];
        char *args[] = {(char *)AANAV_BRIDGE, "--carplay", pid, id, 0};
        (void)unlink("/dev/shmem/cp111-most-output.ring");      /* the same for CarPlay */
        (void)snprintf(pid, sizeof pid, "%d", getpid());
        next[n] = 0;
        if (spawnve(P_NOWAITO, AANAV_BRIDGE, args, next) <= 0) { note("bridge not started, errno", q_errno); goto plain; }
    }
#endif
    next[n++] = "LD_PRELOAD=" LIBRARY;
    next[n] = 0;
    note("with library, start", q_first(STARTS) - '0');
    (void)execve(ORIGINAL, argv, next);
    note("exec failed, errno", q_errno);
plain:
    (void)execve(ORIGINAL, argv, env);
    return 127;
}
