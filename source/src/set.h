#ifndef AANAV_SET_H
#define AANAV_SET_H
#include <stddef.h>
struct settings { int limit, navignore, scene, layout, speed, card, dpi, margin, theme, cpdpi; };
void set_load(struct settings *);                       /* what cannot be read or makes no sense takes its default */
int set_change(struct settings *, const char *key, const char *value);     /* 0 = taken */
int set_text(const struct settings *, char *, size_t);
int set_projection(const struct settings *, char *, size_t);   /* the configuration file both capture libraries read */
const char *set_name(const struct settings *, const char *key);
/* what the phone is asked to draw for each value of cpdpi; everything is reduced to 800x480 */
struct view_size { unsigned short width, height, fps; };
#define VIEW_SIZES 9            /* from the largest to 800x480; at most 9, the index is kept as one digit */
extern const struct view_size view_sizes[VIEW_SIZES];
/* what the phone is asked for at the moment (bridge.c, cp.c): night colours, index of the size set and of the largest one the unit
 * keeps up with (-1 = not looked up yet), a number that is raised to make the phone take notice of night mode again, and one that is raised to make it show its map again */
struct view_wish { int night, size, kick, cap, show; };
extern struct view_wish wish;
void tell_wish(void);
const char *set_label(const struct settings *, const char *key);     /* the same for people */
#endif
