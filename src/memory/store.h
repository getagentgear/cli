#ifndef AGX_MEMORY_STORE_H
#define AGX_MEMORY_STORE_H

/* The memory store behind agx-memory: one SQLite file per store, full-text index on content.
 * Every other file talks to it through this interface, so another store kind is one more .c file. */

#include <stddef.h>

#define AGX_MEMORY_ID_LEN 16

typedef struct {
    char id[AGX_MEMORY_ID_LEN + 1];
    char *content;
    char *source;
    double importance;
    char *metadata; /* JSON object text */
    char *scope;
    char *veracity;
    char *valid_until;    /* YYYY-MM-DD or NULL */
    char *created_at;     /* YYYY-MM-DDTHH:MM:SS, UTC */
    char *invalidated_at; /* NULL while valid */
    char *superseded_by;  /* NULL or an id */
    double score;         /* recall only */
    double fts_score;     /* recall only, 0 to 1 */
} agx_memory;

typedef struct {
    agx_memory *items;
    size_t count;
} agx_memory_list;

typedef struct agx_memory_store agx_memory_store;

typedef struct {
    const char *since; /* inclusive, YYYY-MM-DD[THH:MM:SS] */
    const char *until; /* exclusive; NULL for now */
    const char *contains;
    const char *const *sources;
    size_t source_count;
    const char *const *veracities;
    size_t veracity_count;
    const char *const *projects;
    size_t project_count;
    const char *const *meta_keys; /* exact match on metadata */
    const char *const *meta_values;
    size_t meta_count;
    double min_importance;
    int include_invalidated;
    int limit;
    int offset;
    int ascending;
} agx_list_filter;

/* Error text of the last failed call on this thread, for messages. */
const char *agx_store_error(void);

/* Opens or creates the file (mode 600) and brings its schema to this binary's version. Refuses a
 * file written by a newer agx-memory instead of changing it. */
int agx_store_open(const char *path, agx_memory_store **out);
void agx_store_close(agx_memory_store *store);
int agx_store_schema_version(agx_memory_store *store);

/* m->id is ignored; a new id is written to id_out. created_at NULL means now. */
int agx_store_put(agx_memory_store *store, const agx_memory *m, char id_out[AGX_MEMORY_ID_LEN + 1]);
/* Inserts with the given id and created_at (import). Returns 1 when the id already existed and
 * replace is 0. */
int agx_store_put_exact(agx_memory_store *store, const agx_memory *m, int replace);

/* Keyword search, valid memories only, ranked by fts_weight * text match + importance_weight *
 * importance. Returns 0 with an empty list when the query has no searchable words. */
int agx_store_search(agx_memory_store *store, const char *query, int limit, double fts_weight, double importance_weight,
                    agx_memory_list *out);

/* 0 found, 1 not found, -1 error. */
int agx_store_get(agx_memory_store *store, const char *id, agx_memory *out);
/* content and importance optional (NULL, or importance < 0). 1 when not found. */
int agx_store_update(agx_memory_store *store, const char *id, const char *content, double importance);
/* replacement may be NULL; 1 when the memory or the replacement is not found. */
int agx_store_invalidate(agx_memory_store *store, const char *id, const char *replacement);
/* 1 when not found. */
int agx_store_forget(agx_memory_store *store, const char *id);

int agx_store_list(agx_memory_store *store, const agx_list_filter *filter, agx_memory_list *out);
/* Every memory, oldest first, invalidated ones included (export). */
int agx_store_all(agx_memory_store *store, agx_memory_list *out);

typedef struct {
    long total;
    long valid;
    long invalidated;
    char oldest[32];
    char newest[32];
} agx_store_stats;
int agx_store_stats_get(agx_memory_store *store, agx_store_stats *out);

void agx_memory_free(agx_memory *m);
void agx_memory_list_free(agx_memory_list *list);

#endif
