/* The unit's procman is the system's /proc/dumper: when any process is ended by a fault, it tells the SystemManager, and that one
 * restarts the whole unit unless the program's name is in /extbin/apps/cfg/platform_restart.cfg. The bridge is not in that list.
 * So a fault in the bridge is caught here, written down and turned into an ordinary exit, and a small watcher starts it again. */
#include "q.h"
#include "aanav.h"
typedef void (*fault_handler)(int, void *, void *);
fault_handler signal(int, fault_handler);
int sigprocmask(int, const uint32_t *, uint32_t *);
int spawnve(int, const char *, char *const *, char *const *);
int waitpid(int, int *, int);
void note(const char *what, uint32_t value);
static const char *part = "";
int guard_neon;     /* NEON is in use: a fault may come from it, the next worker does without */

static void fault(int number, void *info, void *context)
{
    char line[1100];
    uint32_t here = (uint32_t)(uintptr_t)line;
    int f, n, i;     /* the last picture stays on show for up to AANAV_FRESH_MS; by then the next worker has taken over */
    n = snprintf(line, sizeof line, "%u %s-bridge fault, signal %d\n", (unsigned)q_ms(), part, number);
    if (n > 0 && (f = open(AANAV_LOG, O_WRONLY | O_CREAT | O_APPEND, 0666)) >= 0) { (void)write(f, line, (size_t)n); close(f); }
    /* what the system laid on this stack for the handler: the registers are in there */
    if ((f = open(AANAV_FAULT, O_WRONLY | O_CREAT | O_APPEND, 0666)) >= 0) {
        const uint32_t *part_of[2] = {info, context};
        for (i = 0; i < 2; ++i) {
            uint32_t at = (uint32_t)(uintptr_t)part_of[i], k;
            if ((at & 3u) || at < here || at - here > 8192u) continue;      /* not on this stack: leave it alone */
            n = snprintf(line, sizeof line, "%s signal %d part %d:", part, number, i);
            for (k = 0; k < 48u && n < (int)sizeof line - 12; ++k) n += snprintf(line + n, sizeof line - (size_t)n, " %08x", (unsigned)part_of[i][k]);
            line[n++] = '\n';
            (void)write(f, line, (size_t)n);
        }
        (void)fsync(f);
        close(f);
    }
    if (guard_neon) (void)q_put(AANAV_NEON, "n", 0);
    _exit(AANAV_FAULT_EXIT);
}

void guard(const char *name)
{
    static const int faults[] = {4, 5, 6, 7, 8, 10, 11, 12};    /* ILL TRAP ABRT EMT FPE BUS SEGV SYS */
    static const uint32_t none[2] = {0, 0};
    unsigned i;
    part = name;
    for (i = 0; i < sizeof faults / sizeof *faults; ++i) (void)signal(faults[i], fault);
    (void)signal(13, (fault_handler)1);
    (void)sigprocmask(2, none, 0);      /* SIG_SETMASK: nothing blocked, a blocked fault would end the process the hard way */
}

/* runs the worker and starts it again after a fault, at most AANAV_MAX_FAULTS times; every other end is final */
int watch(uint32_t target, char *const *args, char *const *env)
{
    int pid, status, faults = 0, got;
    guard("watch");
    for (;;) {
        uint32_t begun = q_ms();
        pid = spawnve(1, AANAV_BRIDGE, args, env);     /* P_NOWAIT */
        if (pid <= 0) { note("worker not started, errno", (uint32_t)q_errno); return 1; }
        while ((got = waitpid(pid, &status, 0)) < 0 && q_errno == EINTR) { }
        if (got != pid || (status & 0xff) || (status >> 8 & 0xff) != AANAV_FAULT_EXIT) return 0;
        if (q_ms() - begun > 60000u) faults = 0;    /* only faults in quick succession add up */
        if (++faults >= AANAV_MAX_FAULTS) { note("too many faults, map off until CarPlay starts again", (uint32_t)faults); return 1; }
        note("worker ended by a fault, starting it again", (uint32_t)faults);
        q_sleep(100);
        if (kill((int)target, 0)) return 0;
    }
}
