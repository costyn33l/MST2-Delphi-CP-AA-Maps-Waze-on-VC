#ifndef AANAV_BOX_H
#define AANAV_BOX_H
#include <stdint.h>
void box_second(const char *text);                      /* the numbers of this second */
/* the map is gone: written down twelve seconds later, with what came before and after. usual = may also be the driver (another view in the
 * cluster, phone unplugged); these must not use up all the room */
void box_event(const char *what, uint32_t value, int usual);
void box_flush(void);                                   /* now, because the program ends */
#endif
