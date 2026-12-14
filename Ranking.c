#include "Ranking.h"

#include <stdlib.h>
#include <string.h>

/* Return 1 if the word at index already appeared earlier in the query. */
static int ranking_is_repeated_word(const RankingQueryTerm terms[], size_t index)
{
    for (size_t earlier = 0; earlier < index; earlier++) {
        if (strcmp(terms[earlier].word, terms[index].word) == 0) {
            return 1;
        }
    }
    return 0;
}

/* Sort by highest score first, then by smallest document ID for ties. */
static int compare_ranking_results(const void *left, const void *right)
{
    const RankingResult *a = (const RankingResult *)left;
    const RankingResult *b = (const RankingResult *)right;

    if (a->score < b->score) return 1;
    if (a->score > b->score) return -1;
    if (a->doc_id < b->doc_id) return -1;
    if (a->doc_id > b->doc_id) return 1;
    return 0;
}

/* Sum the frequencies of distinct query words and return the top k.
 * Count 0 means no matches, -1 means invalid input, and -2 means out of memory.
 * The caller frees the result.
 */
RankingResult *rank_documents(const RankingQueryTerm terms[], size_t term_count,
                              int document_count, int k, int *result_count)
{
    if (result_count == NULL) {
        return NULL;
    }
    *result_count = 0;

    if (document_count < 0 || k <= 0 || (term_count > 0 && terms == NULL)) {
        *result_count = -RANKING_INVALID_INPUT;
        return NULL;
    }

    int has_postings = 0;
    for (size_t index = 0; index < term_count; index++) {
        const RankingQueryTerm *term = &terms[index];
        if (term->word == NULL || term->word[0] == '\0' ||
            (document_count == 0 && term->postings != NULL)) {
            *result_count = -RANKING_INVALID_INPUT;
            return NULL;
        }
        if (term->postings != NULL) {
            has_postings = 1;
        }
    }
    if (!has_postings) {
        return NULL;
    }

    /* Start each document's score at zero. */
    int *scores = malloc((size_t)document_count * sizeof(int));
    if (scores == NULL) {
        *result_count = -RANKING_OUT_OF_MEMORY;
        return NULL;
    }
    for (int doc_id = 0; doc_id < document_count; doc_id++) {
        scores[doc_id] = 0;
    }

    /* Count each distinct query word once. */
    for (size_t index = 0; index < term_count; index++) {
        if (ranking_is_repeated_word(terms, index)) {
            continue;
        }
        const Posting *posting = terms[index].postings;
        while (posting != NULL) {
            int doc_id = posting->doc_id;
            int frequency = posting->frequency;
            if (doc_id < 0 || doc_id >= document_count || frequency <= 0) {
                free(scores);
                *result_count = -RANKING_INVALID_INPUT;
                return NULL;
            }
            scores[doc_id] += frequency;
            posting = posting->next;
        }
    }

    /* Count the documents that received a score. */
    int matches = 0;
    for (int doc_id = 0; doc_id < document_count; doc_id++) {
        if (scores[doc_id] > 0) {
            matches++;
        }
    }
    if (matches == 0) {
        free(scores);
        return NULL;
    }

    /* Copy the matching documents into the result array. */
    RankingResult *results = malloc((size_t)matches * sizeof(RankingResult));
    if (results == NULL) {
        free(scores);
        *result_count = -RANKING_OUT_OF_MEMORY;
        return NULL;
    }
    int result_index = 0;
    for (int doc_id = 0; doc_id < document_count; doc_id++) {
        if (scores[doc_id] > 0) {
            results[result_index].doc_id = doc_id;
            results[result_index].score = scores[doc_id];
            result_index++;
        }
    }
    free(scores);

    qsort(results, (size_t)matches, sizeof(*results),
          compare_ranking_results);
    if (matches > k) {
        matches = k;
    }
    *result_count = matches;
    return results;
}
