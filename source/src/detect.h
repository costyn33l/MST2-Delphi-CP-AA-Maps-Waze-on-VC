/* Which software is on this unit, and does the mod fit it? Included by tool.c. Nothing here changes the unit.
 *
 * 1. A version of the table in factory.h: recognised by the NavigationServer (or CarPlay), wherever its original lies.
 * 2. Any other version: every firmware leaves its own list of files on the unit (/extbin/apps/hashes.txt, SHA-1 of every 512 KB). A program
 *    that agrees with that list is the untouched factory file, whatever the version is. The place where the map picture is handed over
 *    is looked for by the code of the function (encode.h) and must exist exactly once, and the CarPlay libraries must be the known ones.
 *
 * The results are the same variables a fixed version would have: size and SHA-256 of the originals. */
#define HASHES APPS "/hashes.txt"
#define GAL APPS "/lib/libautoreceiver.so.1"
#define VERSION_TXT APPS "/cfg/version.txt"
#define HMI_MAX 16384u
static struct pinned stock_nav, stock_cp, stock_aa, stock_hmi, hmi_patched;     /* size 0 = not found */
static struct {
    const struct known *row;    /* 0 = not in the table */
    int aa, ignore, seen_nav;   /* GAL_: which Android Auto part fits, 0 = none; NavIgnore fits; there is a NavigationServer */
    unsigned places;            /* how often the picture function was found */
    uint32_t encode;
    char variant[96], hmi[40], why[160];
} unit;
static char pin_hex[5][65], hmi_was[HMI_MAX], hmi_now[HMI_MAX];
static unsigned hmi_size;

/* ---- the firmware's own list ---- */
static const char *const listed_name[4] = {"bin/AndroidAuto", "bin/CarPlay", "bin/NavigationServer", "hmi/HMI/runHMI.sh"};
static struct listed { uint32_t size; unsigned n; char sum[32][41]; } listed[4];
static int quoted(const char *line, const char *key, char *to, unsigned size)     /* key = "to" */
{
    unsigned k = (unsigned)strlen(key), n = 0;
    if (strncmp(line, key, k)) return 0;
    for (line += k; *line && *line != '"'; ++line) if (*line != ' ' && *line != '=' && (*line < '0' || *line > '9')) return 0;
    if (*line++ != '"') return 0;
    while (*line && *line != '"' && n + 1u < size) to[n++] = *line++;
    to[n] = 0;
    return *line == '"';
}
static int read_list(void)
{
    char line[256], v[200];
    struct listed *l = 0;
    unsigned at = 0, i;
    int f = open(HASHES, O_RDONLY), n, k;
    if (f < 0) return -1;
    while ((n = read(f, block, sizeof block)) > 0) for (k = 0; k < n; ++k) {
        if (block[k] != '\n') { if (at + 1u < sizeof line) line[at++] = (char)block[k]; continue; }
        line[at] = 0; at = 0;
        if (quoted(line, "FileName", v, sizeof v)) { for (l = 0, i = 0; i < 4u; ++i) if (!strcmp(v, listed_name[i])) { l = &listed[i]; l->size = 0; l->n = 0; } }
        else if (l && quoted(line, "FileSize", v, sizeof v)) for (i = 0; v[i] >= '0' && v[i] <= '9'; ++i) l->size = l->size * 10u + (uint32_t)(v[i] - '0');
        else if (l && quoted(line, "CheckSum", v, sizeof v) && strlen(v) == 40u && l->n < 32u) memcpy(l->sum[l->n++], v, 41);
    }
    close(f);
    return 0;
}
/* 1 = this file is the one of the list; then its size and SHA-256 are kept */
static int genuine(const char *path, const struct listed *l, struct pinned *pin, char hex[65])
{
    struct sha all; struct sha1 part; char sum[41];
    uint32_t total = 0, left = 524288u;
    unsigned k = 0, i;
    int f, n, good = 1;
    if (!l->size || !l->n || (f = open(path, O_RDONLY)) < 0) return 0;
    if (lseek(f, 0, SEEK_END) != (long)l->size || lseek(f, 0, SEEK_SET)) { close(f); return 0; }
    sha_init(&all); sha1_init(&part);
    while (good && (n = read(f, block, sizeof block)) > 0) {
        sha_add(&all, block, (size_t)n);
        for (i = 0; i < (unsigned)n;) {
            unsigned take = (unsigned)n - i < left ? (unsigned)n - i : left;
            sha1_add(&part, block + i, take);
            i += take; total += take; left -= take;
            if (!left || total == l->size) { sha1_end(&part, sum); if (k >= l->n || strcmp(sum, l->sum[k])) { good = 0; break; } ++k; sha1_init(&part); left = 524288u; }
        }
    }
    close(f);
    if (!good || total != l->size || k != l->n) return 0;
    sha_end(&all, hex);
    pin->size = total; pin->sha = hex;
    return 1;
}

/* ---- the NavigationServer ---- */
/* counts the places in the program where the picture function lies; -1 = not a program of the expected kind */
static int find_encode(const char *path, uint32_t *address)
{
    static uint32_t w[8192 + ENCODE_WORDS];
    uint32_t head[ENCODE_HEAD], at = 0, text;
    unsigned have = 0, i, k, count = 0;
    int f, n;
    if ((f = open(path, O_RDONLY)) < 0) return -1;
    if (read(f, head, sizeof head) != (int)sizeof head || !(text = encode_text(head)) || lseek(f, 0, SEEK_SET)) { close(f); return -1; }
    while ((n = read(f, w + have, 8192u * 4u)) > 0) {
        have += (unsigned)n / 4u;
        for (i = 0; i + ENCODE_WORDS <= have; ++i) if (w[i] == encode_head[0] && at + i * 4u + ENCODE_WORDS * 4u <= text && encode_is(w + i)) { ++count; *address = NAV_BASE + at + i * 4u; }
        if ((unsigned)n % 4u) break;
        for (k = 0; i + k < have; ++k) w[k] = w[i + k];
        at += i * 4u; have = k;
    }
    close(f);
    return (int)count;
}

/* ---- the start file of the HMI ---- */
/* The unit checks length and CRC32 of runHMI.sh. NavIgnore needs one more line in it. Room comes from empty lines, the rest is filled with
 * a comment at the end, and four letters of that comment bring the CRC32 back to the old value. */
static const char ignore_line[] = "BOOTCLASSPATH=\"$BOOTCLASSPATH -Xbootclasspath/p:$MIBJAR/NavActiveIgnore.jar\"\n";
static uint32_t crc_of(const char *p, unsigned n)
{
    static uint32_t t[256];
    uint32_t c = 0xffffffffu, x;
    unsigned i, k;
    if (!t[1]) for (i = 0; i < 256u; ++i) { for (x = i, k = 0; k < 8u; ++k) x = x & 1u ? x >> 1 ^ 0xedb88320u : x >> 1; t[i] = x; }
    while (n--) c = c >> 8 ^ t[(c ^ (uint8_t)*p++) & 255u];
    return c;       /* without the final inversion */
}
/* the four bytes that take the CRC from "now" to "want" */
static uint32_t crc_bridge(uint32_t now, uint32_t want)
{
    uint32_t t[256], x;
    unsigned i, k;
    for (i = 0; i < 256u; ++i) { for (x = i, k = 0; k < 8u; ++k) x = x & 1u ? x >> 1 ^ 0xedb88320u : x >> 1; t[i] = x; }
    for (k = 0; k < 4u; ++k) { for (i = 0; i < 255u && t[i] >> 24 != want >> 24; ++i) { } want = (want ^ t[i]) << 8 | i; }
    return want ^ now;
}
static int load(const char *path, char *to) { int f = open(path, O_RDONLY), n = 0, k; if (f < 0) return -1; while (n < (int)HMI_MAX && (k = read(f, to + n, HMI_MAX - (unsigned)n)) > 0) n += k; close(f); return n; }
/* the end of the one line that sets BOOTCLASSPATH to the HMI's own files; 0 = not as expected */
static unsigned class_line(const char *t, unsigned n)
{
    static const char key[] = "\nBOOTCLASSPATH=\"/ifs1/";
    unsigned i, end = 0;
    for (i = 0; i + sizeof key < n; ++i) {
        if (!memcmp(t + i, "<<", 2)) return 0;
        if (memcmp(t + i, key, sizeof key - 1u)) continue;
        if (end) return 0;
        for (end = i + 1u; end < n && t[end] != '\n'; ++end) { }
        if (++end >= n) return 0;
    }
    return end;
}
/* makes hmi_now from hmi_was; 0 = done */
static int hmi_build(void)
{
    const unsigned add = sizeof ignore_line - 1u, room = add + 16u;
    unsigned n = hmi_size, after = class_line(hmi_was, n), i, k, at = 0, freed = 0, first = n, tries;
    uint32_t want = crc_of(hmi_was, n), four;
    if (!after || hmi_was[n - 1u] != '\n') return -1;
    /* empty lines, from the end on, until there is enough room */
    for (i = n; i-- > 2u && freed < room;) if (hmi_was[i] == '\n' && hmi_was[i - 1u] == '\n' && hmi_was[i - 2u] != '\\') { ++freed; first = i; }
    if (freed < room) return -1;
    for (i = 0; i < n; ++i) {
        if (i == after) { memcpy(hmi_now + at, ignore_line, add); at += add; }
        if (i >= first && hmi_was[i] == '\n' && hmi_was[i - 1u] == '\n' && hmi_was[i - 2u] != '\\') continue;
        hmi_now[at++] = hmi_was[i];
    }
    if (at + 12u > n) return -1;
    hmi_now[at] = '#';
    for (i = at + 1u; i < n; ++i) hmi_now[i] = '-';
    for (tries = 0; tries < 17576u; ++tries) {      /* until the four are letters or signs that can be printed */
        for (k = tries, i = 0; i < 3u; ++i, k /= 26u) hmi_now[at + 2u + i] = (char)('a' + k % 26u);
        four = crc_bridge(crc_of(hmi_now, n - 4u), want);
        for (i = 0; i < 4u; ++i) { hmi_now[n - 4u + i] = (char)(four >> 8 * i); if ((four >> 8 * i & 255u) < 0x21u || (four >> 8 * i & 255u) > 0x7eu) break; }
        if (i == 4u) return crc_of(hmi_now, n) == want ? 0 : -1;
    }
    return -1;
}
/* 1 = the file is hmi_was with NavIgnore's line, made by this or the well-known patch: apart from comments, empty lines and echo the same */
static int hmi_like(const char *path)
{
    static char t[HMI_MAX];
    const char *a = hmi_was, *b = t, *x, *y;
    const unsigned add = sizeof ignore_line - 1u;
    int n = load(path, t), lines = 0;
    if (n != (int)hmi_size || crc_of(t, (unsigned)n) != crc_of(hmi_was, hmi_size)) return 0;
    for (;;) {
        for (;; a = x + 1) { for (x = a; x < hmi_was + hmi_size && *x != '\n'; ++x) { } if (a >= hmi_was + hmi_size || (x != a && *a != '#' && strncmp(a, "echo ", 5))) break; }
        for (;; b = y + 1) {
            for (y = b; y < t + n && *y != '\n'; ++y) { }
            if (b >= t + n) break;
            if (y - b + 1 == (int)add && !memcmp(b, ignore_line, add - 1u)) { ++lines; continue; }
            if (y != b && *b != '#' && strncmp(b, "echo ", 5)) break;
        }
        if (a >= hmi_was + hmi_size || b >= t + n) return a >= hmi_was + hmi_size && b >= t + n && lines == 1;
        if (x - a != y - b || memcmp(a, b, (size_t)(x - a))) return 0;
        a = x + 1; b = y + 1;
    }
}
/* the start file with NavIgnore for a version without a fixed one: what lies on the unit already, or a new one */
static void hmi_find(void)
{
    static const char *const at[] = {HMI_NEW, HMI_SH};
    struct sha s;
    unsigned i;
    uint32_t size;
    hmi_patched.size = 0;
    if (!unit.ignore) return;
    for (i = 0; i < 2u; ++i) if (hmi_like(at[i]) && !measure(at[i], &size, pin_hex[4], HMI_MAX)) { hmi_patched.size = size; hmi_patched.sha = pin_hex[4]; return; }
    if (hmi_build()) { unit.ignore = 0; return; }
    sha_init(&s); sha_add(&s, (const uint8_t *)hmi_now, hmi_size); sha_end(&s, pin_hex[4]);
    hmi_patched.size = hmi_size; hmi_patched.sha = pin_hex[4];
}

/* ---- all together ---- */
/* the places where an original can lie: the unit, the copy of the mod, the backup on a card */
static const char *place(unsigned what, unsigned i)
{
    static const char *const live[4] = {BIN "/AndroidAuto", BIN "/CarPlay", BIN "/NavigationServer", HMI_SH};
    static const char *const saved[4] = {AANAV_ORIG_AA, AANAV_ORIG_CP, AANAV_ORIG_NAV, HMI_SAVED};
    static const char *const more[4] = {0, 0, AANAV_OLD_NAV, HMI_BAK};
    static const char *const cards[4][2] = {{"/sdc1/BACKUP/AndroidAuto", "/sdc0/BACKUP/AndroidAuto"}, {"/sdc1/BACKUP/CarPlay", "/sdc0/BACKUP/CarPlay"},
                                            {"/sdc1/BACKUP/NavigationServer", "/sdc0/BACKUP/NavigationServer"}, {"/sdc1/BACKUP/runHMI.sh", "/sdc0/BACKUP/runHMI.sh"}};
    return i == 0 ? live[what] : i == 1 ? saved[what] : i == 2 ? more[what] : cards[what][i - 3u];
}
static const char *find_pinned(unsigned what, const struct pinned *p) { unsigned i; for (i = 0; i < 5u; ++i) if (place(what, i) && is(place(what, i), p) == 1) return place(what, i); return 0; }
static void read_words(void)
{
    char t[600];
    unsigned i, n = 0;
    int f = open(VERSION_TXT, O_RDONLY), k = f < 0 ? -1 : read(f, t, sizeof t - 1u);
    if (f >= 0) close(f);
    t[k > 0 ? k : 0] = 0;
    for (i = 0; t[i]; ++i) if ((!i || t[i - 1u] == '\n') && !strncmp(t + i, "Variant = ", 10)) { for (i += 10u; (unsigned char)t[i] > ' ' && n + 1u < sizeof unit.variant; ++i) unit.variant[n++] = t[i]; break; }
    if (!n) memcpy(unit.variant, "unknown", 8);
    for (i = 0, n = 0; i + 9u < hmi_size; ++i) if ((!i || hmi_was[i - 1u] == '\n') && !memcmp(hmi_was + i, "VERSION=", 8)) { for (i += 8u; i < hmi_size && (unsigned char)hmi_was[i] > ' ' && n + 1u < sizeof unit.hmi; ++i) unit.hmi[n++] = hmi_was[i]; break; }
}
static void detect(void)
{
    static struct pinned *const pins[4] = {&stock_aa, &stock_cp, &stock_nav, &stock_hmi};
    static const char *const names[4] = {"AndroidAuto", "CarPlay", "NavigationServer", "runHMI.sh"};
    const char *from[4] = {0, 0, 0, 0};
    unsigned i, k;
    int n;
    memset(&unit, 0, sizeof unit);
    for (i = 0; i < 4u; ++i) pins[i]->size = 0, pins[i]->sha = "";
    hmi_patched.size = 0; hmi_patched.sha = "";
    unit.seen_nav = q_exists(BIN "/NavigationServer");
    for (k = 0; k < COUNT(known) && !unit.row; ++k) if (find_pinned(2, &known[k].nav)) unit.row = &known[k];
    for (k = 0; k < COUNT(known) && !unit.row; ++k) if (find_pinned(1, &known[k].cp)) unit.row = &known[k];
    if (unit.row) {
        stock_aa = unit.row->aa; stock_cp = unit.row->cp; stock_nav = unit.row->nav; stock_hmi = unit.row->hmi; hmi_patched = unit.row->hmi_ignore;
        unit.encode = unit.row->encode; unit.places = 1; unit.aa = unit.row->gal; unit.ignore = 1;
        from[3] = find_pinned(3, &stock_hmi);
    } else {
        if (read_list()) snprintf(unit.why, sizeof unit.why, "unknown version, and %s is missing, so nothing can be checked", HASHES);
        for (i = 0; i < 4u; ++i) for (k = 0; k < 5u && !from[i]; ++k) if (place(i, k) && genuine(place(i, k), &listed[i], pins[i], pin_hex[i])) from[i] = place(i, k);
        if (!unit.seen_nav) snprintf(unit.why, sizeof unit.why, "this unit has no navigation (STD2 or STD2Plus); the map in the cluster needs STD2Nav");
        for (i = 0; i < 4u && !unit.why[0]; ++i) if (!from[i]) snprintf(unit.why, sizeof unit.why, "%s is not the factory file of this version, and the original was not found", names[i]);
        if (from[2]) { n = find_encode(from[2], &unit.encode); unit.places = n > 0 ? (unsigned)n : 0u; }
        if (!unit.why[0] && unit.places != 1u) snprintf(unit.why, sizeof unit.why, "the picture function was found %u times in this NavigationServer, it has to be exactly once", unit.places);
        unit.aa = is(GAL, &stock_gal[GAL_0879]) == 1 ? GAL_0879 : is(GAL, &stock_gal[GAL_0883]) == 1 ? GAL_0883 : GAL_OTHER;
    }
    hmi_size = 0;
    if (from[3] && (n = load(from[3], hmi_was)) > 0 && n < (int)HMI_MAX) hmi_size = (unsigned)n;
    read_words();
    if (!unit.row) for (i = 0; i < COUNT(ignore_fits); ++i) if (!strcmp(unit.hmi, ignore_fits[i])) unit.ignore = 1;
    if (!hmi_patched.size) { if (hmi_size) hmi_find(); else unit.ignore = unit.row != 0; }
}
