/* report.h - Statistics and Reporting (Section 4.0 item 6)
 * All print_* functions take a FILE*, so the same code writes to the
 * console (stdout) and to report.txt - no duplicated formatting code.
 */
#ifndef REPORT_H
#define REPORT_H
#include <stdio.h>
#include <stddef.h>

#include "LoadDocuments.h"
#include "InvertedIndex.h"

typedef struct {                 /* one per document (filled by loader) */
    int    id;
    char   filename[256];
    size_t bytes;
    size_t total_terms;
    size_t unique_terms;
} DocStats;

typedef struct {                 /* derived from DocStats[] */
    size_t num_docs, empty_docs, total_terms;
    size_t min_terms, max_terms;
    int    min_doc_id, max_doc_id;
    double avg_terms;
} CollectionStats;

typedef struct {                 /* filled by the inverted-index module */
    size_t unique_terms;         /* vocabulary size            */
    size_t total_postings;       /* sum of posting-list lengths */
    size_t max_postings;         /* longest posting list        */
    char   max_postings_term[64];
} IndexStats;

typedef struct {                 /* one per ranked hit */
    int    doc_id;
    char   filename[256];
    double score;
    char   matched_terms[256];   /* e.g. "renewable, energy" */
} SearchResult;

DocStats *create_doc_stats(const DocumentCollection *docs, const Term *index);
void create_index_stats(const Term *index, IndexStats *stats);
void compute_collection_stats(const DocStats *docs, size_t n, CollectionStats *cs);
void print_collection_stats(FILE *out, const CollectionStats *cs, const IndexStats *is);
void print_doc_stats(FILE *out, const DocStats *docs, size_t n);
void print_index_stats(FILE *out, const IndexStats *is, const CollectionStats *cs);
void print_results(FILE *out, const char *query, const SearchResult *r,
                   size_t n, double elapsed_ms);

/* File output. Return 1 on success, 0 on failure (e.g. cannot open file). */
int save_report_txt(const char *path, const DocStats *docs, size_t n,
                    const IndexStats *is, const char *query,
                    const SearchResult *res, size_t nres, double elapsed_ms);
int save_results_csv(const char *path, const char *query,
                     const SearchResult *res, size_t nres);

#endif

