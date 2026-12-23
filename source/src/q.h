#ifndef AANAV_Q_H
#define AANAV_Q_H
/* Declarations for the QNX 6.5 libc of the unit (constants as used by the other MST2 projects and checked in their binaries). */
#include <stddef.h>
#include <stdint.h>
#include <stdarg.h>
typedef int ssize_t_q;
#define O_RDONLY 0x0000
#define O_WRONLY 0x0001
#define O_RDWR 0x0002
#define O_APPEND 0x0008
#define O_NONBLOCK 0x0080
#define O_CREAT 0x0100
#define O_TRUNC 0x0200
#define O_EXCL 0x0400
#define O_CLOEXEC 0x2000
#define PROT_READ 0x100
#define PROT_WRITE 0x200
#define MAP_SHARED 1
#define MAP_FAILED ((void *)-1)
#define SEEK_SET 0
#define SEEK_END 2
#define ENOENT 2
#define EINTR 4
#define EEXIST 17
#define CLOCK_MONOTONIC 2
struct qts { uint32_t sec; int32_t nsec; };
int open(const char *, int, ...);
int close(int);
int read(int, void *, size_t);
int write(int, const void *, size_t);
long lseek(int, long, int);
int ftruncate(int, long);
int fsync(int);
void sync(void);
void *mmap(void *, size_t, int, int, int, long);
int munmap(void *, size_t);
int unlink(const char *);
int rmdir(const char *);
int rename(const char *, const char *);
int mkdir(const char *, unsigned);
int chmod(const char *, unsigned);
int access(const char *, int);
int getpid(void);
int getppid(void);
int kill(int, int);
int nanosleep(const struct qts *, struct qts *);
int clock_gettime(int, struct qts *);
int devctl(int, int, void *, size_t, int *);
int execve(const char *, char *const *, char *const *);
int setprio(int, int);
void _exit(int);
int *__get_errno_ptr(void);
int snprintf(char *, size_t, const char *, ...);
int vsnprintf(char *, size_t, const char *, va_list);
void *memcpy(void *, const void *, size_t);
void *memset(void *, int, size_t);
int memcmp(const void *, const void *, size_t);
size_t strlen(const char *);
int strcmp(const char *, const char *);
int strncmp(const char *, const char *, size_t);
#define q_errno (*__get_errno_ptr())
static inline uint32_t q_ms(void)
{
    struct qts t;
    if (clock_gettime(CLOCK_MONOTONIC, &t)) return 0;
    t.sec = t.sec * 1000u + (uint32_t)t.nsec / 1000000u;
    return t.sec ? t.sec : 1u;
}
static inline void q_sleep(unsigned ms) { struct qts t = {ms / 1000u, (int32_t)(ms % 1000u) * 1000000}; (void)nanosleep(&t, 0); }
static inline int q_exists(const char *p) { return access(p, 0) == 0; }
/* absent only when the lookup says so: any other answer counts as "present" */
static inline int q_absent(const char *p) { return access(p, 0) != 0 && q_errno == ENOENT; }
static inline int q_first(const char *p) { char c = 0; int f = open(p, O_RDONLY); if (f < 0) return -1; if (read(f, &c, 1) != 1) c = 0; close(f); return (unsigned char)c; }
static inline int q_put(const char *p, const char *t, int persist)
{
    int f = open(p, O_WRONLY | O_CREAT | O_TRUNC, 0666), n = (int)strlen(t), ok;
    if (f < 0) return -1;
    ok = write(f, t, (size_t)n) == n;
    if (persist && fsync(f)) ok = 0;
    if (close(f)) ok = 0;
    return ok ? 0 : -1;
}
#endif
