/* tokenizer.h - Tokenization and text normalization (Section 4.0 item 2)
 *
 * RULES (document these in your report):
 *  1. A token is a maximal run of ASCII letters/digits.
 *  2. Every other character (space, punctuation, symbols, non-ASCII bytes,
 *     newlines) is a separator.  "renewable-energy" -> renewable, energy.
 *  3. Letters are converted to lowercase.
 *  4. An apostrophe between two alphanumerics is dropped, not a split:
 *     "don't" -> "dont".
 *  5. Tokens longer than MAX_TOKEN_LEN-1 are truncated (rest is skipped).
 *  6. Empty tokens are never produced.
 *  7. Optional stopword removal using a fixed, sorted list (binary search).
 *
 * The SAME functions are used for documents and queries, so they always
 * normalize identically.
 */
#ifndef TOKENIZER_H
#define TOKENIZER_H
#include <stddef.h>

#define MAX_TOKEN_LEN   64
#define MAX_QUERY_TERMS 32

/* Extract next token from *cursor into out (lowercase, NUL-terminated).
 * Advances *cursor. Returns 1 if a token was produced, 0 at end of text. */
int tokenizer_next(const char **cursor, char *out, size_t out_size);

/* Returns 1 if word is in the stopword list. */
int is_stopword(const char *word);

/* Per-text counts. */
typedef struct {
    size_t total_terms;   /* every token kept (repeats counted)  */
    size_t unique_terms;  /* distinct tokens                     */
} TermCounts;

/* Tokenize text and count total/unique terms. skip_stop: 1 = drop stopwords. */
int count_terms(const char *text, int skip_stop, TermCounts *out);

/* Normalize a user query into distinct terms ("energy energy" -> "energy").
 * Returns number of terms written to terms[] (0 = empty/invalid query). */
int query_normalize(const char *query, char terms[][MAX_TOKEN_LEN],
                    int max_terms, int skip_stop);

#endif
