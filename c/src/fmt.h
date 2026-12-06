/* Internal: tiny string builder for alert and error messages.
 *
 * The core may not use stdio (no snprintf on every target), so messages are
 * built with these helpers. They never write past the buffer: text that does
 * not fit is cut off, and the buffer always ends with '\0'.
 *
 * Not part of the public API (lives in src/, not include/).
 */
#ifndef PETCARE_FMT_H
#define PETCARE_FMT_H

#include <stddef.h>

typedef struct {
    char *buf;
    size_t size; /* capacity including the final '\0' */
    size_t len;
} pc_strbuf_t;

void pc_sb_init(pc_strbuf_t *sb, char *buf, size_t size);
void pc_sb_str(pc_strbuf_t *sb, const char *text);
void pc_sb_int(pc_strbuf_t *sb, long value);
/* Two digits with a leading zero, for HH:MM. */
void pc_sb_2digits(pc_strbuf_t *sb, int value);
/* Like Python f"{value:.<decimals>f}" (0..6 decimals). */
void pc_sb_fixed(pc_strbuf_t *sb, double value, int decimals);
/* Like Python f"{value}" / repr() of a float, e.g. 33.0, 32.5, 0.1. */
void pc_sb_repr(pc_strbuf_t *sb, double value);

#endif
