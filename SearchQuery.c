#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "SearchQuery.h"
#include "Ranking.h"
#include "Tokenizer.h"

static const Term *find_term(const Term *index, const char *word)
{
    while (index != NULL) {
        if (strcmp(index->word, word) == 0) {
            return index;
        }
        index = index->next;
    }
    return NULL;
}

static void append_matched_term(char destination[],
                                size_t destination_size,
                                const char *term)
{
    size_t used = strlen(destination);
    size_t needed = strlen(term);
    size_t separator = (used > 0) ? 2 : 0;

    if (used + separator + needed + 1 > destination_size) {
        return;
    }

    if (separator > 0) {
        strcat(destination, ", ");
    }
    strcat(destination, term);
}

static void collect_matched_terms(SearchHit *hit,
                                  const RankingQueryTerm query_terms[],
                                  size_t term_count)
{
    for (size_t i = 0; i < term_count; i++) {
        const Posting *posting = query_terms[i].postings;

        while (posting != NULL) {
            if (posting->doc_id == hit->doc_id) {
                append_matched_term(hit->matched_terms,
                                    sizeof(hit->matched_terms),
                                    query_terms[i].word);
                break;
            }
            posting = posting->next;
        }
    }
}

void free_search_results(SearchResults *results)
{
    if (results == NULL) {
        return;
    }

    free(results->items);
    results->items = NULL;
    results->count = 0;
}

int execute_query(const char *raw_query,
                  const DocumentCollection *docs,
                  const Term *index,
                  int top_k,
                  SearchResults *out)
{
    if (out == NULL) {
        return -1;
    }

    free_search_results(out);

    if (raw_query == NULL || docs == NULL || docs->items == NULL ||
        docs->count <= 0 || top_k <= 0) {
        return -1;
    }

    char words[MAX_QUERY_TERMS][MAX_TOKEN_LEN];
    int term_count = query_normalize(raw_query, words,
                                     MAX_QUERY_TERMS, 0);

    if (term_count == 0) {
        return 0;
    }

    RankingQueryTerm query_terms[MAX_QUERY_TERMS];

    for (int i = 0; i < term_count; i++) {
        const Term *found = find_term(index, words[i]);

        query_terms[i].word = words[i];
        query_terms[i].postings = (found != NULL) ? found->postings : NULL;
    }

    int ranked_count = 0;
    RankingResult *ranked = rank_documents(
        query_terms,
        (size_t)term_count,
        docs->count,
        top_k,
        &ranked_count
    );

    if (ranked_count < 0) {
        free(ranked);
        return -1;
    }

    if (ranked_count == 0) {
        free(ranked);
        return 0;
    }

    out->items = calloc((size_t)ranked_count, sizeof(SearchHit));
    if (out->items == NULL) {
        free(ranked);
        return -1;
    }

    out->count = ranked_count;

    for (int i = 0; i < ranked_count; i++) {
        int doc_id = ranked[i].doc_id;

        if (doc_id < 0 || doc_id >= docs->count ||
            docs->items[doc_id].doc_id != doc_id) {
            free(ranked);
            free_search_results(out);
            return -1;
        }

        out->items[i].doc_id = doc_id;
        out->items[i].score = ranked[i].score;
        strcpy(out->items[i].filename, docs->items[doc_id].filename);
        out->items[i].matched_terms[0] = '\0';

        collect_matched_terms(&out->items[i], query_terms,
                              (size_t)term_count);
    }

    free(ranked);
    return out->count;
}

void display_search_results(const SearchResults *results)
{
    if (results == NULL || results->count == 0) {
        printf("No matching documents found.\n");
        return;
    }

    printf("\nTop %d Result(s):\n", results->count);
    printf("%-5s %-7s %-28s %-8s %s\n",
           "Rank", "Doc ID", "File", "Score", "Matched Terms");

    for (int i = 0; i < results->count; i++) {
        printf("%-5d %-7d %-28.28s %-8d %s\n",
               i + 1,
               results->items[i].doc_id,
               results->items[i].filename,
               results->items[i].score,
               results->items[i].matched_terms);
    }
}
