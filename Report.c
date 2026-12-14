#include "Report.h"
#include <string.h>
#include <stdlib.h>
#include <time.h>

void compute_collection_stats(const DocStats *docs, size_t n, CollectionStats *cs)
{
    size_t i;
    memset(cs, 0, sizeof *cs);
    if (!docs || n == 0) return;
    cs->num_docs = n;
    cs->min_terms = docs[0].total_terms;
    cs->max_terms = docs[0].total_terms;
    cs->min_doc_id = cs->max_doc_id = docs[0].id;
    for (i = 0; i < n; i++) {
        cs->total_terms += docs[i].total_terms;
        if (docs[i].total_terms == 0) cs->empty_docs++;
        if (docs[i].total_terms < cs->min_terms) {
            cs->min_terms = docs[i].total_terms; cs->min_doc_id = docs[i].id;
        }
        if (docs[i].total_terms > cs->max_terms) {
            cs->max_terms = docs[i].total_terms; cs->max_doc_id = docs[i].id;
        }
    }
    cs->avg_terms = (double)cs->total_terms / (double)n;
}

void print_collection_stats(FILE *out, const CollectionStats *cs, const IndexStats *is)
{
    fprintf(out, "=== Collection Statistics ===\n");
    fprintf(out, "Documents          : %zu (%zu empty)\n", cs->num_docs, cs->empty_docs);
    fprintf(out, "Total terms        : %zu\n", cs->total_terms);
    if (is) fprintf(out, "Unique terms       : %zu\n", is->unique_terms);
    fprintf(out, "Avg terms / doc    : %.2f\n", cs->avg_terms);
    fprintf(out, "Shortest document  : ID %d (%zu terms)\n", cs->min_doc_id, cs->min_terms);
    fprintf(out, "Longest document   : ID %d (%zu terms)\n", cs->max_doc_id, cs->max_terms);
}

void print_doc_stats(FILE *out, const DocStats *docs, size_t n)
{
    size_t i;
    fprintf(out, "=== Per-Document Statistics ===\n");
    fprintf(out, "%-5s %-30s %10s %10s %10s\n",
            "ID", "File", "Bytes", "Terms", "Unique");
    for (i = 0; i < n; i++)
        fprintf(out, "%-5d %-30.30s %10zu %10zu %10zu\n", docs[i].id,
                docs[i].filename, docs[i].bytes,
                docs[i].total_terms, docs[i].unique_terms);
}

void print_index_stats(FILE *out, const IndexStats *is, const CollectionStats *cs)
{
    double avg = is->unique_terms ? (double)is->total_postings / (double)is->unique_terms : 0.0;
    fprintf(out, "=== Index Statistics ===\n");
    fprintf(out, "Unique terms (vocabulary)  : %zu\n", is->unique_terms);
    fprintf(out, "Total postings             : %zu\n", is->total_postings);
    fprintf(out, "Avg postings per term      : %.2f\n", avg);
    fprintf(out, "Longest posting list       : %zu (\"%s\")\n",
            is->max_postings, is->max_postings_term);
    if (cs && cs->total_terms)
        fprintf(out, "Postings / total terms     : %.3f\n",
                (double)is->total_postings / (double)cs->total_terms);
}

void print_results(FILE *out, const char *query, const SearchResult *r,
                   size_t n, double elapsed_ms)
{
    size_t i;
    fprintf(out, "Query: \"%s\"\n", query ? query : "");
    if (n == 0) {
        fprintf(out, "No documents matched your query.\n");
    } else {
        fprintf(out, "%-5s %-5s %-28s %8s  %s\n",
                "Rank", "DocID", "File", "Score", "Matched Terms");
        for (i = 0; i < n; i++)
            fprintf(out, "%-5zu %-5d %-28.28s %8.2f  %s\n", i + 1,
                    r[i].doc_id, r[i].filename, r[i].score, r[i].matched_terms);
    }
    fprintf(out, "(%zu result(s) shown, search time %.3f ms)\n", n, elapsed_ms);
}

int save_report_txt(const char *path, const DocStats *docs, size_t n,
                    const IndexStats *is, const char *query,
                    const SearchResult *res, size_t nres, double elapsed_ms)
{
    CollectionStats cs;
    time_t now = time(NULL);
    FILE *fp = fopen(path, "w");
    if (!fp) return 0;

    compute_collection_stats(docs, n, &cs);
    fprintf(fp, "Document Search System Report\nGenerated: %s\n", ctime(&now));
    print_collection_stats(fp, &cs, is);
    fputc('\n', fp);
    if (is) { print_index_stats(fp, is, &cs); fputc('\n', fp); }
    print_doc_stats(fp, docs, n);
    if (query) { fputc('\n', fp); print_results(fp, query, res, nres, elapsed_ms); }

    return fclose(fp) == 0;      /* detects write errors on close */
}

static void csv_field(FILE *fp, const char *s)   /* quote + escape " */
{
    fputc('"', fp);
    for (; *s; s++) { if (*s == '"') fputc('"', fp); fputc(*s, fp); }
    fputc('"', fp);
}

int save_results_csv(const char *path, const char *query,
                     const SearchResult *res, size_t nres)
{
    size_t i;
    FILE *fp = fopen(path, "w");
    if (!fp) return 0;
    fprintf(fp, "query,rank,doc_id,file,score,matched_terms\n");
    for (i = 0; i < nres; i++) {
        csv_field(fp, query ? query : ""); fprintf(fp, ",%zu,%d,", i + 1, res[i].doc_id);
        csv_field(fp, res[i].filename);    fprintf(fp, ",%.4f,", res[i].score);
        csv_field(fp, res[i].matched_terms); fputc('\n', fp);
    }
    return fclose(fp) == 0;
}

DocStats *create_doc_stats(const DocumentCollection *docs, const Term *index) {

    if (docs == NULL || docs->items == NULL || docs->count == 0) {
        return NULL;
    }

    DocStats *stats = calloc((size_t)docs->count, sizeof(DocStats));

    if (stats == NULL) {
        return NULL;
    }

    for (int i = 0; i < docs->count; i++) {

        stats[i].id = docs->items[i].doc_id;

        snprintf(stats[i].filename,
                 sizeof(stats[i].filename),
                 "%s",
                 docs->items[i].filename);

        stats[i].bytes = docs->items[i].raw_text
                       ? strlen(docs->items[i].raw_text)
                       : 0;

        const Term *current = index;

        while (current != NULL) {

            const Posting *posting = current->postings;

            while (posting != NULL) {

                if (posting->doc_id == docs->items[i].doc_id) {
                    stats[i].unique_terms++;
                    stats[i].total_terms += (size_t)posting->frequency;
                }

                posting = posting->next;
            }

            current = current->next;
        }
    }
    

    return stats;
}

void create_index_stats(const Term *index, IndexStats *stats) {

    if (stats == NULL) {
        return;
    }

    memset(stats, 0, sizeof(IndexStats));

    const Term *current = index;

    while (current != NULL) {

        stats->unique_terms++;

        size_t posting_count = 0;
        const Posting *posting = current->postings;

        while (posting != NULL) {
            posting_count++;
            posting = posting->next;
        }

        stats->total_postings += posting_count;

        if (posting_count > stats->max_postings) {
            stats->max_postings = posting_count;

            snprintf(stats->max_postings_term,
                     sizeof(stats->max_postings_term),
                     "%s",
                     current->word);
        }

        current = current->next;
    }
}