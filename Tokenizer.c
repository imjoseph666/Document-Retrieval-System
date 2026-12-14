#include "Tokenizer.h"
#include <ctype.h>
#include <stdlib.h>
#include <string.h>

/* ---------- tokenizer ---------- */
int tokenizer_next(const char **cursor, char *out, size_t out_size)
{
    const unsigned char *p;
    size_t len = 0;

    if (!cursor || !*cursor || !out || out_size < 2) return 0;
    p = (const unsigned char *)*cursor;

    while (*p && !isalnum(*p)) p++;              /* skip separators */
    if (!*p) { *cursor = (const char *)p; return 0; }

    while (*p) {
        if (isalnum(*p)) {
            if (len + 1 < out_size) out[len++] = (char)tolower(*p);
            p++;
        } else if (*p == '\'' && len > 0 && isalnum(p[1])) {
            p++;                                  /* don't -> dont */
        } else {
            break;
        }
    }
    out[len] = '\0';
    *cursor = (const char *)p;
    return 1;
}

/* ---------- stopwords (MUST stay sorted for bsearch) ---------- */
static const char *STOPWORDS[] = {
    "a","an","and","are","as","at","be","but","by","for","if","in","into",
    "is","it","no","not","of","on","or","such","that","the","their","then",
    "there","these","they","this","to","was","will","with"
};
#define N_STOP (sizeof STOPWORDS / sizeof STOPWORDS[0])

static int cmp_word(const void *key, const void *elem)
{
    return strcmp((const char *)key, *(const char *const *)elem);
}

int is_stopword(const char *word)
{
    return bsearch(word, STOPWORDS, N_STOP, sizeof STOPWORDS[0], cmp_word) != NULL;
}

/* ---------- tiny hash set of strings (for unique-term counting) ---------- */
typedef struct { char **slot; size_t cap, size; } StrSet;

static unsigned long hash_str(const char *s)           /* djb2 */
{
    unsigned long h = 5381;
    while (*s) h = h * 33 + (unsigned char)*s++;
    return h;
}

static int set_init(StrSet *s)
{
    s->cap = 1024; s->size = 0;
    s->slot = calloc(s->cap, sizeof *s->slot);
    return s->slot != NULL;
}

static void set_free(StrSet *s)
{
    size_t i;
    for (i = 0; i < s->cap; i++) free(s->slot[i]);
    free(s->slot);
}

static int set_grow(StrSet *s)
{
    StrSet n;
    size_t i;
    n.cap = s->cap * 2; n.size = s->size;
    n.slot = calloc(n.cap, sizeof *n.slot);
    if (!n.slot) return 0;
    for (i = 0; i < s->cap; i++) {
        size_t j;
        if (!s->slot[i]) continue;
        j = hash_str(s->slot[i]) % n.cap;
        while (n.slot[j]) j = (j + 1) % n.cap;
        n.slot[j] = s->slot[i];
    }
    free(s->slot);
    *s = n;
    return 1;
}

/* returns 1 = newly added, 0 = already present, -1 = out of memory */
static int set_add(StrSet *s, const char *w)
{
    size_t j;
    char *copy;
    if (s->size * 2 >= s->cap && !set_grow(s)) return -1;
    j = hash_str(w) % s->cap;
    while (s->slot[j]) {
        if (strcmp(s->slot[j], w) == 0) return 0;
        j = (j + 1) % s->cap;
    }
    copy = malloc(strlen(w) + 1);
    if (!copy) return -1;
    strcpy(copy, w);
    s->slot[j] = copy;
    s->size++;
    return 1;
}

/* ---------- counting ---------- */
int count_terms(const char *text, int skip_stop, TermCounts *out)
{
    StrSet set;
    char tok[MAX_TOKEN_LEN];
    const char *cur = text;
    int r;

    if (!out) return 0;
    out->total_terms = out->unique_terms = 0;
    if (!text) return 1;                       /* empty doc: zeros, not an error */
    if (!set_init(&set)) return 0;

    while (tokenizer_next(&cur, tok, sizeof tok)) {
        if (skip_stop && is_stopword(tok)) continue;
        out->total_terms++;
        r = set_add(&set, tok);
        if (r < 0) { set_free(&set); return 0; }
    }
    out->unique_terms = set.size;
    set_free(&set);
    return 1;
}

/* ---------- query ---------- */
int query_normalize(const char *query, char terms[][MAX_TOKEN_LEN],
                    int max_terms, int skip_stop)
{
    char tok[MAX_TOKEN_LEN];
    const char *cur = query;
    int n = 0, i, dup;

    if (!query || !terms || max_terms <= 0) return 0;
    while (n < max_terms && tokenizer_next(&cur, tok, sizeof tok)) {
        if (skip_stop && is_stopword(tok)) continue;
        dup = 0;
        for (i = 0; i < n; i++)
            if (strcmp(terms[i], tok) == 0) { dup = 1; break; }
        if (!dup) { strcpy(terms[n], tok); n++; }
    }
    return n;
}

