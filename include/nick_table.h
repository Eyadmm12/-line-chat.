/* Case-insensitive nickname -> client slot hash table (open addressing). */
#ifndef LC_NICK_TABLE_H
#define LC_NICK_TABLE_H

#include <stddef.h>
#include "protocol.h"

typedef struct {
    char name[LC_MAX_NICK + 1];  /* empty string = free entry */
    int slot;
} nick_entry;

typedef struct {
    nick_entry *entries;
    size_t capacity;             /* power of two */
    size_t count;
} nick_table;

int  nick_table_init(nick_table *t, size_t max_names); /* 0 on success */
void nick_table_free(nick_table *t);
/* 0 on success; -1 if the name is taken, invalid or the table is full. */
int  nick_table_add(nick_table *t, const char *name, int slot);
int  nick_table_find(const nick_table *t, const char *name);   /* slot or -1 */
int  nick_table_remove(nick_table *t, const char *name);       /* 0 if removed */

#endif
