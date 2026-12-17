/* Protocol limits and validation rules shared by server and clients. */
#ifndef LC_PROTOCOL_H
#define LC_PROTOCOL_H

#include <stddef.h>
#include <stdint.h>

#define LC_DEFAULT_HOST "127.0.0.1"
#define LC_DEFAULT_PORT 5555
#define LC_MAX_LINE 512          /* longest line a client may send, without CR/LF */
#define LC_MAX_NICK 16
#define LC_MAX_SERVER_LINE 600   /* "<nick> " + LC_MAX_LINE, with headroom */

int lc_valid_nick(const char *nick);
/* A line is valid text if it holds no NUL or control bytes (TAB is allowed). */
int lc_valid_text(const char *line, size_t len);
/* Parses a whole decimal number in [min, max]. Returns 0 on success. */
int lc_parse_number(const char *text, long min, long max, long *out);

#endif
