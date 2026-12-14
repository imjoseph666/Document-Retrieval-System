#ifndef SEARCH_QUERY_H
#define SEARCH_QUERY_H

#include "LoadDocuments.h"
#include "InvertedIndex.h"

#define SEARCH_MAX_MATCHED_TERMS 256

typedef struct {
    int doc_id;
    char filename[MAX_FILENAME_LEN];
    int score; /* sum of term frequencies across distinct query terms */
    char matched_terms[SEARCH_MAX_MATCHED_TERMS];
} SearchHit;

typedef struct {
    SearchHit *items;
    int count;
} SearchResults;

/* Search the inverted index and return at most top_k ranked results.
   Returns number of results, 0 for no matches, or -1 on error.
   The SearchResults object must be initialized as {NULL, 0} before first use. */
int execute_query(const char *raw_query,
                  const DocumentCollection *docs,
                  const Term *index,
                  int top_k,
                  SearchResults *out);

void free_search_results(SearchResults *results);
void display_search_results(const SearchResults *results);

#endif
