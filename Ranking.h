#ifndef RANKING_H
#define RANKING_H

#include <stdlib.h>
#include "RelevanceIndex.h"

typedef struct {
    const char *word;
    const Posting *postings;
} RankingQueryTerm;

typedef struct {
    int doc_id;
    int score;
} RankingResult;

typedef enum {
    RANKING_OK,
    RANKING_INVALID_INPUT,
    RANKING_OUT_OF_MEMORY
} RankingStatus;

/* Pass term_count normalized words and their posting list heads.
 * Use NULL for a missing word. IDs run from 0 to document_count - 1. k must be positive.
 * Results are sorted by highest score first, then by smallest ID for ties.
 * result_count must point to an int. It receives 0 for no matches, -1 for invalid
 * input, -2 for out of memory, or the number of results returned (at most k).
 * The caller frees the returned array.
 */
RankingResult *rank_documents(const RankingQueryTerm terms[], size_t term_count,
                              int document_count, int k, int *result_count);

#endif
