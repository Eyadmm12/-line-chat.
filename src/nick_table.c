#include "nick_table.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>

/* FNV-1a over the lower-cased name. */
static size_t hash_name(const char *s)
{
    uint32_t h = 2166136261u;

    for (; *s != '\0'; s++) {
        h ^= (uint32_t)tolower((unsigned char)*s);
        h *= 16777619u;
    }
    return h;
}

static int same_name(const char *a, const char *b)
{
    while (*a != '\0' && tolower((unsigned char)*a) == tolower((unsigned char)*b)) {
        a++;
        b++;
    }
    return *a == '\0' && *b == '\0';
}

int nick_table_init(nick_table *t, size_t max_names)
{
    size_t capacity = 8;

    while (capacity < max_names * 2) {
        capacity *= 2;
    }
    t->entries = calloc(capacity, sizeof *t->entries);
    t->capacity = t->entries != NULL ? capacity : 0;
    t->count = 0;
    return t->entries != NULL ? 0 : -1;
}

void nick_table_free(nick_table *t)
{
    free(t->entries);
    t->entries = NULL;
    t->capacity = t->count = 0;
}

/* Index of the entry holding name, or of the free entry where it would go. */
static size_t probe(const nick_table *t, const char *name)
{
    size_t i = hash_name(name) & (t->capacity - 1);

    while (t->entries[i].name[0] != '\0' && !same_name(t->entries[i].name, name)) {
        i = (i + 1) & (t->capacity - 1);
    }
    return i;
}

int nick_table_add(nick_table *t, const char *name, int slot)
{
    size_t i;

    /* At least one entry stays free so that probing always terminates. */
    if (!lc_valid_nick(name) || t->count + 1 >= t->capacity) {
        return -1;
    }
    i = probe(t, name);
    if (t->entries[i].name[0] != '\0') {
        return -1;
    }
    snprintf(t->entries[i].name, sizeof t->entries[i].name, "%s", name);
    t->entries[i].slot = slot;
    t->count++;
    return 0;
}

int nick_table_find(const nick_table *t, const char *name)
{
    size_t i;

    if (!lc_valid_nick(name)) {
        return -1;
    }
    i = probe(t, name);
    return t->entries[i].name[0] != '\0' ? t->entries[i].slot : -1;
}

int nick_table_remove(nick_table *t, const char *name)
{
    size_t mask = t->capacity - 1;
    size_t hole;
    size_t i;

    if (!lc_valid_nick(name)) {
        return -1;
    }
    hole = probe(t, name);
    if (t->entries[hole].name[0] == '\0') {
        return -1;
    }
    /* Backward-shift deletion keeps probe chains intact without tombstones. */
    for (i = (hole + 1) & mask; t->entries[i].name[0] != '\0'; i = (i + 1) & mask) {
        size_t home = hash_name(t->entries[i].name) & mask;

        if (((i - home) & mask) >= ((i - hole) & mask)) {
            t->entries[hole] = t->entries[i];
            hole = i;
        }
    }
    t->entries[hole].name[0] = '\0';
    t->count--;
    return 0;
}
