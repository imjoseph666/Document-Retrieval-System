#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <time.h>

#include "InvertedIndex.h"
#include "LoadDocuments.h"
#include "Ranking.h"
#include "Report.h"
#include "SearchQuery.h"

#define DOCUMENT_FOLDER "./sample_docs"
#define REPORT_FILENAME "report.txt"
#define CSV_FILENAME "search_results.csv"
#define TOP_K 10

/* Skips whitespace in text */
static char *skip_whitespace(char *text) 
{
    while (isspace((unsigned char)*text)) {
        text++;
    }
    return text;
}

/* Reads user input for menu */

static int read_menu_choice(int *choice)
{
    char input[64];
    char *endptr;
    long value;

    if (fgets(input, sizeof(input), stdin) == NULL) {
        return 0;
    }

    /* Skip leading whitespace */
    char *ptr = skip_whitespace(input);

    /* Check whether input is empty */
    if (*ptr == '\0' || *ptr == '\n') {
        return -1;
    }

    /* Convert input into an integer */
    value = strtol(ptr, &endptr, 10);

    /* Check whether any digits were converted */
    if (ptr == endptr) {
        return -1;
    }

    /* Skip trailing whitespace */
    endptr = skip_whitespace(endptr);

    /* Reject invalid characters and choices */
    if (*endptr != '\0' && *endptr != '\n') {
        return -1;
    }

    /* Check valid menu range */
    if (value < 1 || value > 7) {
        return -1;
    }

    *choice = (int)value;
    return 1;
}


/* User must press enter everytime */
static void wait_for_enter(void) 
{
    printf("\nPress Enter to return to the main menu...");
    while (getchar() != '\n' && !feof(stdin)) {
    }
}

static int read_query(char query[], size_t size)
{
    size_t length;
    int ch;

    if (query == NULL || size < 2 || fgets(query, (int)size, stdin) == NULL) {
        return 0;
    }

    length = strcspn(query, "\n");
    if (query[length] == '\n') {
        query[length] = '\0';
        return 1;
    }

    /* A full buffer without newline may be a truncated query. */
    ch = getchar();
    if (ch != '\n' && ch != EOF) {
        while (ch != '\n' && ch != EOF) {
            ch = getchar();
        }
        query[0] = '\0';
        printf("Query is too long. Please enter fewer than %zu characters.\n", size);
        return -1;
    }

    return 1;
}

static SearchResult *convert_search_results(const SearchResults *results)
{
    if (results == NULL || results->count == 0) {
        return NULL;
    }

    SearchResult *converted =
        calloc((size_t)results->count, sizeof(SearchResult));

    if (converted == NULL) {
        return NULL;
    }

    for (int i = 0; i < results->count; i++) {
        converted[i].doc_id = results->items[i].doc_id;
        strcpy(converted[i].filename, results->items[i].filename);
        converted[i].score = (double)results->items[i].score;
        strcpy(converted[i].matched_terms, results->items[i].matched_terms);
    }

    return converted;
}

/* Prints the menu */
static void print_menu(void) 
{
    printf("\nWelcome to the Document Retrieval System!\n\n");
    printf("1. Load Document Collection\n");
    printf("2. Build Index\n");
    printf("3. Show Statistics\n");
    printf("4. Search\n");
    printf("5. View Documents\n");
    printf("6. Save Report\n");
    printf("7. Exit\n");
    printf("Enter your choice: ");
}

/* Function to show statistics */
static void show_statistics(const DocumentCollection *docs, const Term *index, int index_built)
{
    if (docs->count == 0) {
        printf("Please load documents first.\n");
        return;
    }

    /* For counting how much empty documents there are */
    if (!index_built) {
        int empty_docs = 0;

        for (int i = 0; i < docs->count; i++) {
            if (docs->items[i].is_empty) {
                empty_docs++;
            }
        }

        printf("\n========== DOCUMENT STATISTICS ==========\n");
        printf("Total documents: %d\n", docs->count);
        printf("Empty documents: %d\n", empty_docs);
        printf("Non-empty documents: %d\n", docs->count - empty_docs);
        printf("Build the index to view term and posting statistics.\n");
        return;
    }

    DocStats *doc_stats = create_doc_stats(docs, index);
    if (doc_stats == NULL) {
        printf("Could not create document statistics.\n");
        return;
    }

    IndexStats index_stats;
    CollectionStats collection_stats;

    create_index_stats(index, &index_stats);
    compute_collection_stats(doc_stats, (size_t)docs->count, &collection_stats);

    printf("\n");
    print_collection_stats(stdout, &collection_stats, &index_stats);
    printf("\n");
    print_index_stats(stdout, &index_stats, &collection_stats);
    printf("\n");
    print_doc_stats(stdout, doc_stats, (size_t)docs->count);

    free(doc_stats);
}

int main(void)
{
    Term *index = NULL;
    int index_built = 0;
    int choice;
    DocumentCollection docs;
    SearchResults search_results = {NULL, 0};
    char last_query[256] = "";
    double last_search_time = 0.0;
    int has_search = 0;

    init_doc_collection(&docs);

    while (1) {
        int input_status;

        print_menu();
        input_status = read_menu_choice(&choice);

        while (input_status != 1) {
            if (input_status == 0) {
                printf("\nInput ended. Exiting program.\n");
                free_search_results(&search_results);
                free_index(index);
                free_doc_collection(&docs);
                return 0;
            }

            printf("Please enter a valid choice from 1 to 7: ");
            input_status = read_menu_choice(&choice);
        }

        switch (choice) {
            case 1:  // Load Documents 
            {
                if (docs.count > 0) {
                    printf("Documents have already been loaded.\n");
                    break;
                }

                printf("\n========== LOADING DOCUMENTS ==========\n");
                int loaded = load_docs_from_folder(&docs, DOCUMENT_FOLDER, 0);

                if (loaded == 0) {
                    printf("No documents were loaded. Check the folder path.\n");
                    break;
                }

                printf("Successfully loaded %d document(s).\n", loaded);
                printf("========== LOADED DOCUMENTS ==========\n");

                for (int i = 0; i < docs.count; i++) {
                    printf("[%d] %s\n",
                           docs.items[i].doc_id,
                           docs.items[i].filename);
                }
                break;
            }

            case 2: // Inverted Index
            {
                if (docs.count == 0) {
                    printf("Please load documents first.\n");
                    break;
                }

                if (index_built) { // Prevents index from being continuously rebuilt
                    printf("Index has already been built.\n");
                    break;
                }

                int index_ok = 1; //index_ok becomes 0 if an error occurs. It indicates whether index operation is successful or not.
                for (int i = 0; i < docs.count; i++) { // for loop to build index.
                    if (!index_document(docs.items[i].raw_text, docs.items[i].doc_id, &index)) // Uses ! operator here so that if index_document is 0, if condition executes and index_ok becomes 0.
                    {
                        index_ok = 0;
                        break;
                    }
                }

                if (!index_ok) { // Executes ONLY if index wasn't successfully built
                    free_index(index);
                    index = NULL;
                    printf("Index construction failed. Memory was released; please try again.\n");
                    break;
                }

                index_built = 1;
                printf("Index successfully built.\n");
                break;
            }

            case 3: // Shows Statistics
                show_statistics(&docs, index, index_built);
                break;

            case 4: // Search and Query
            {
                if (docs.count == 0) { // Checks if documents have been loaded or not.
                    printf("Please load documents first.\n");
                    break;
                }

                if (!index_built) { // If Index hasn't been built, breaks out of switch
                    printf("Please build the index first.\n");
                    break;
                }

                char query[256];
                printf("Enter your search query: "); // Search query input from user.

                int query_status = read_query(query, sizeof(query));
                if (query_status == 0) {
                    printf("Input ended.\n");
                    break;
                }
                if (query_status < 0) {
                    break;
                }
                if (query[0] == '\0') {
                    printf("Please enter a non-empty search query.\n");
                    break;
                }

                clock_t start = clock(); // To measure how long search operation uses. Used for benchmarking and evaluating search performance
                int count = execute_query(query, &docs, index, TOP_K, &search_results);
                clock_t end = clock();

                if (count < 0) {
                    printf("Search failed. Check memory availability and input.\n");
                    has_search = 0;
                    break;
                }

                last_search_time = ((double)(end - start) / CLOCKS_PER_SEC) * 1000.0; // To calculate how much time search took by taking the difference of starting time and ending time
                strcpy(last_query, query);
                has_search = 1;

                display_search_results(&search_results); // Displays results
                printf("Search time: %.3f ms\n", last_search_time); // Displays search time in miliseconds
                break;
            }

            case 5: // View Documents
            {
                if (docs.count == 0) {
                    printf("Please load documents first.\n");
                    break;
                }

                printf("\n========== DOCUMENT COLLECTION ==========\n"); // This section is for displaying statistics of documents

                for (int i = 0; i < docs.count; i++) {
                    printf("Document ID: %d\n", docs.items[i].doc_id);
                    printf("File name: %s\n", docs.items[i].filename);
                    printf("Status: %s\n", docs.items[i].is_empty ? "Empty" : "Non-Empty"); // if 1, it's Empty, if it's 0, it's not empty.
                    printf("----------------------------------\n");
                }
                break;
            }

            case 6: // Report
            {
                if (docs.count == 0) {
                    printf("Please load documents first.\n");
                    break;
                }

                if (!index_built) {
                    printf("Please build the index before saving the report.\n");
                    break;
                }

                DocStats *doc_stats = create_doc_stats(&docs, index); // Statistics for individual documents
                if (doc_stats == NULL) { // If error occurs, ie. pointer not returned.
                    printf("Could not create document statistics.\n");
                    break;
                }

                IndexStats index_stats; // Statistics for the entire inverted index.
                create_index_stats(index, &index_stats);

                SearchResult *report_results = NULL;
                size_t report_result_count = 0;

                if (has_search) {
                    report_results = convert_search_results(&search_results);

                    if (search_results.count > 0 && report_results == NULL) {
                        printf("Could not prepare search results for the report.\n");
                        free(doc_stats);
                        break;
                    }

                    report_result_count = (size_t)search_results.count;
                }

                int saved = save_report_txt(
                    REPORT_FILENAME, doc_stats, (size_t)docs.count, &index_stats,
                    has_search ? last_query : NULL, report_results, report_result_count, last_search_time
                );

                if (saved) {
                    printf("Report saved to %s\n", REPORT_FILENAME);
                } else {
                    printf("Could not save the report.\n");
                }

                if (has_search) {
                    if (save_results_csv(CSV_FILENAME, last_query, report_results, report_result_count)) { 
                        printf("Search results saved to %s\n", CSV_FILENAME);
                    } else {
                        printf("Could not save the CSV results.\n");
                    }
                }

                free(report_results);
                free(doc_stats);
                break;
            }

            case 7: // Exits program and frees up search results, index and doc_collection
                printf("Exiting program.\n"); 
                free_search_results(&search_results);
                free_index(index);
                free_doc_collection(&docs);
                return 0;
        }
        wait_for_enter(); // Throughout entire program, pauses and waits for user to enter

    }
}
