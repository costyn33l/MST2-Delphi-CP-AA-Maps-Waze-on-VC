/* what FFmpeg's objects (built with newlib headers) expect, mapped to the unit's libc */
extern int *__get_errno_ptr(void);
int *__errno(void) { return __get_errno_ptr(); }
/* memalign of the unit's libc (QNX 6.5) often returns up to 8 bytes less than asked for: the end mark of the heap block is overwritten
 * by whoever uses the full size, and a later free() crashes. Shown with the unit's own libc in an emulator, and eight times in the car.
 * malloc is sound and gives 8 byte alignment, which is all that FFmpeg needs without assembler code. */
void *malloc(unsigned);
void __real_free(void *);
void *memcpy(void *, const void *, unsigned);
/* So FFmpeg's three memory calls are answered here: 64 byte alignment (its NEON code relies on 16), room behind the block for code that
 * reads a little too far, and in front of it the real address, the size and a mark. */
struct head { void *real; unsigned size, mark[2]; };
#define MARK 0x414e4156u
void *__wrap_memalign(unsigned alignment, unsigned size)
{
    char *real, *p;
    struct head *h;
    (void)alignment;
    if (size > 0x7fffff00u || !(real = malloc(size + 64u + sizeof *h + 64u))) return 0;
    p = (char *)(((unsigned)real + sizeof *h + 63u) & ~63u);
    h = (struct head *)(void *)p - 1;
    h->real = real; h->size = size; h->mark[0] = h->mark[1] = MARK;
    return p;
}
void __wrap_free(void *p)
{
    struct head *h = (struct head *)p - 1;
    if (!p) return;
    if ((unsigned)p & 63u || h->mark[0] != MARK || h->mark[1] != MARK) { __real_free(p); return; }     /* not from here */
    h->mark[0] = 0;
    __real_free(h->real);
}
void *__wrap_realloc(void *p, unsigned size)
{
    void *next = __wrap_memalign(64, size ? size : 1u);
    if (next && p) { unsigned old = ((struct head *)p - 1)->size; memcpy(next, p, old < size ? old : size); __wrap_free(p); }
    return next;
}
/* newlib's stdio anchor; only code that writes messages would use it, and the decoder's messages are switched off */
static int nothing[64];
void *_impure_ptr = nothing;
int __xpg_strerror_r(int e, char *b, unsigned n) { (void)e; if (n) b[0] = 0; return 0; }
