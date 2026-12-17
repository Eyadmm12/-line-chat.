#include "protocol.h"

#include <ctype.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>

int lc_valid_nick(const char *nick)
{
    size_t len = strlen(nick);

    if (len == 0 || len > LC_MAX_NICK) {
        return 0;
    }
    for (size_t i = 0; i < len; i++) {
        unsigned char c = (unsigned char)nick[i];

        if (c > 127 || (!isalnum(c) && c != '_' && c != '-')) {
            return 0;
        }
    }
    return 1;
}

int lc_valid_text(const char *line, size_t len)
{
    for (size_t i = 0; i < len; i++) {
        unsigned char c = (unsigned char)line[i];

        if ((c < 32 && c != '\t') || c == 127) {
            return 0;
        }
    }
    return 1;
}

int lc_parse_number(const char *text, long min, long max, long *out)
{
    char *end = NULL;
    long value;

    errno = 0;
    value = strtol(text, &end, 10);
    if (errno != 0 || end == text || *end != '\0' || value < min || value > max) {
        return -1;
    }
    *out = value;
    return 0;
}
