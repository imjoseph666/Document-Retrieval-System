#include <gtk/gtk.h>
#include <stdlib.h>
#include <string.h>
#include "LoadDocuments.h"
#include "InvertedIndex.h"
#include "Report.h"

#include "SearchQuery.h"


#define DOCUMENT_FOLDER "./sample_docs"
#define TOP_K 10

/* Shared application data used by GUI callbacks. */
static DocumentCollection documents;
static Term *index_head = NULL;
static int index_built = 0;
static SearchResults search_results = {NULL, 0};
static GtkLabel *gui_status_label = NULL;
static GtkLabel *gui_load_result_label = NULL;
static GtkLabel *gui_index_result_label = NULL;
static GtkLabel *gui_stats_result_label = NULL;
static GtkLabel *gui_search_results_label = NULL;
static GtkLabel *gui_documents_result_label = NULL;
static GtkLabel *gui_report_result_label = NULL;
static char last_search_query[512] = "";
static double last_search_elapsed_ms = 0.0;

/* Apply CSS styling to the application. */
static void apply_css(void)
{
    GtkCssProvider *provider;
    GdkDisplay *display;

    const char *css =
        "window {"
        "   background-color: #f4f6fa;"
        "}"

        ".app-header {"
        "   background-color: #1e293b;"
        "   padding: 18px 22px;"
        "}"

        ".app-title {"
        "   color: white;"
        "   font-size: 20px;"
        "   font-weight: bold;"
        "}"

        ".header-label {"
        "   color: #cbd5e1;"
        "   font-size: 12px;"
        "}"

        ".sidebar {"
        "   background-color: #e9eef5;"
        "   padding: 18px 14px;"
        "}"

        ".sidebar-title {"
        "   color: #64748b;"
        "   font-size: 11px;"
        "   font-weight: bold;"
        "   margin-bottom: 8px;"
        "}"

        ".nav-button {"
        "   background-color: transparent;"
        "   color: #334155;"
        "   border: none;"
        "   border-radius: 7px;"
        "   padding: 11px;"
        "}"

        ".nav-button:hover {"
        "   background-color: #d5dfec;"
        "}"

        ".content-area {"
        "   background-color: #f8fafc;"
        "   padding: 25px;"
        "}"

        ".page-title {"
        "   color: #172033;"
        "   font-size: 25px;"
        "   font-weight: bold;"
        "}"

        ".description {"
        "   color: #64748b;"
        "   font-size: 13px;"
        "}"

        ".search-entry {"
        "   background-color: white;"
        "   color: #172033;"
        "   border: 1px solid #cbd5e1;"
        "   border-radius: 7px;"
        "   padding: 10px;"
        "}"

        ".search-entry:focus {"
        "   border-color: #2563eb;"
        "}"

        ".primary-button {"
        "   background-color: #2563eb;"
        "   color: white;"
        "   border: none;"
        "   border-radius: 7px;"
        "   padding: 10px 18px;"
        "   font-weight: bold;"
        "}"

        ".primary-button:hover {"
        "   background-color: #1d4ed8;"
        "}"

        ".results-title {"
        "   color: #172033;"
        "   font-size: 16px;"
        "   font-weight: bold;"
        "}"

        ".results-area {"
        "   background-color: white;"
        "   border: 1px solid #e2e8f0;"
        "   border-radius: 9px;"
        "   padding: 18px;"
        "}"

        ".results-label {"
        "   color: #94a3b8;"
        "   font-size: 13px;"
        "}"

        ".status-bar {"
        "   background-color: #e2e8f0;"
        "   padding: 10px 20px;"
        "}"

        ".status-label {"
        "   color: #475569;"
        "   font-size: 12px;"
        "}";

    provider = gtk_css_provider_new();
    gtk_css_provider_load_from_string(provider, css);

    display = gdk_display_get_default();

    gtk_style_context_add_provider_for_display(
        display,
        GTK_STYLE_PROVIDER(provider),
        GTK_STYLE_PROVIDER_PRIORITY_APPLICATION
    );

    g_object_unref(provider);
}

/* Switch the visible page when a navigation button is clicked. */
static void on_nav_button_clicked(GtkButton *button, gpointer user_data)
{
    GtkStack *stack = GTK_STACK(user_data);

    const char *page_name =
        g_object_get_data(G_OBJECT(button), "page-name");

    if (page_name != NULL) {
        gtk_stack_set_visible_child_name(stack, page_name);
    }
}

/* Load the document collection when the Load Documents button is clicked. */
static void on_load_documents_clicked(GtkButton *button, gpointer user_data)
{
    int loaded;
    GString *message;

    (void)button;
    (void)user_data;

    if (documents.count > 0) {
        gtk_label_set_text(
            gui_load_result_label,
            "Documents have already been loaded."
        );
        gtk_label_set_text(
            gui_status_label,
            "Status: Document collection already loaded"
        );
        return;
    }

    loaded = load_docs_from_folder(&documents, DOCUMENT_FOLDER, 0);

    if (loaded <= 0) {
        gtk_label_set_text(
            gui_load_result_label,
            "No documents were loaded. Check that the sample_docs folder exists beside GUI.exe and contains .txt files."
        );
        gtk_label_set_text(gui_status_label, "Status: Document loading failed");
        return;
    }

    message = g_string_new(NULL);
    g_string_append_printf(message, "Successfully loaded %d document(s):\n", loaded);

    for (int i = 0; i < documents.count; i++) {
        g_string_append_printf(
            message,
            "ID %d — %s\n",
            documents.items[i].doc_id,
            documents.items[i].filename
        );
    }

    gtk_label_set_text(gui_load_result_label, message->str);
    gtk_label_set_text(gui_status_label, "Status: Documents loaded successfully");
    g_string_free(message, TRUE);
}

/* Build the inverted index from the documents already loaded in memory. */
static void on_build_index_clicked(GtkButton *button, gpointer user_data)
{
    (void)button;
    (void)user_data;

    if (documents.count == 0) {
        gtk_label_set_text(
            gui_index_result_label,
            "Please load documents before building the index."
        );
        gtk_label_set_text(
            gui_status_label,
            "Status: Cannot build index — no documents loaded"
        );
        return;
    }

    if (index_built) {
        gtk_label_set_text(
            gui_index_result_label,
            "The inverted index has already been built."
        );
        gtk_label_set_text(
            gui_status_label,
            "Status: Index already built"
        );
        return;
    }

    for (int i = 0; i < documents.count; i++) {
        if (!index_document(
                documents.items[i].raw_text,
                documents.items[i].doc_id,
                &index_head)) {
            free_index(index_head);
            index_head = NULL;

            gtk_label_set_text(
                gui_index_result_label,
                "Index construction failed. Any partially allocated index was released. Please try again."
            );
            gtk_label_set_text(
                gui_status_label,
                "Status: Index construction failed"
            );
            return;
        }
    }

    index_built = 1;

    char message[160];
    g_snprintf(
        message,
        sizeof(message),
        "Inverted index successfully built for %d document(s).",
        documents.count
    );

    gtk_label_set_text(gui_index_result_label, message);
    gtk_label_set_text(
        gui_status_label,
        "Status: Inverted index built successfully"
    );
}

/* Calculate and display collection and inverted-index statistics. */
static void on_show_statistics_clicked(GtkButton *button, gpointer user_data)
{
    DocStats *doc_stats;
    IndexStats index_stats;
    CollectionStats collection_stats;
    GString *output;

    (void)button;
    (void)user_data;

    if (documents.count == 0) {
        gtk_label_set_text(
            gui_stats_result_label,
            "Please load documents before viewing statistics."
        );
        gtk_label_set_text(
            gui_status_label,
            "Status: Statistics unavailable — no documents loaded"
        );
        return;
    }

    if (!index_built) {
        gtk_label_set_text(
            gui_stats_result_label,
            "Documents are loaded, but the inverted index has not been built. Build the index first to view complete statistics."
        );
        gtk_label_set_text(
            gui_status_label,
            "Status: Build the index to view statistics"
        );
        return;
    }

    doc_stats = create_doc_stats(&documents, index_head);
    if (doc_stats == NULL) {
        gtk_label_set_text(
            gui_stats_result_label,
            "Could not create document statistics. Please try again."
        );
        gtk_label_set_text(
            gui_status_label,
            "Status: Could not calculate statistics"
        );
        return;
    }

    create_index_stats(index_head, &index_stats);
    compute_collection_stats(
        doc_stats,
        (size_t)documents.count,
        &collection_stats
    );

    output = g_string_new(NULL);

    g_string_append(output, "COLLECTION STATISTICS\n");
    g_string_append_printf(
        output,
        "Total documents: %zu\n"
        "Empty documents: %zu\n"
        "Non-empty documents: %zu\n"
        "Total terms: %zu\n"
        "Unique terms: %zu\n"
        "Average terms per document: %.2f\n"
        "Shortest document: ID %d (%zu terms)\n"
        "Longest document: ID %d (%zu terms)\n\n",
        collection_stats.num_docs,
        collection_stats.empty_docs,
        collection_stats.num_docs - collection_stats.empty_docs,
        collection_stats.total_terms,
        index_stats.unique_terms,
        collection_stats.avg_terms,
        collection_stats.min_doc_id,
        collection_stats.min_terms,
        collection_stats.max_doc_id,
        collection_stats.max_terms
    );

    g_string_append(output, "INVERTED INDEX STATISTICS\n");

    double average_postings = index_stats.unique_terms
        ? (double)index_stats.total_postings / (double)index_stats.unique_terms
        : 0.0;

    g_string_append_printf(
        output,
        "Unique terms (vocabulary): %zu\n"
        "Total postings: %zu\n"
        "Average postings per term: %.2f\n"
        "Longest posting list: %zu (\"%s\")\n",
        index_stats.unique_terms,
        index_stats.total_postings,
        average_postings,
        index_stats.max_postings,
        index_stats.max_postings_term
    );

    if (collection_stats.total_terms > 0) {
        g_string_append_printf(
            output,
            "Postings / total terms: %.3f\n",
            (double)index_stats.total_postings /
                (double)collection_stats.total_terms
        );
    }

    g_string_append(output, "\nPER-DOCUMENT STATISTICS\n");
    g_string_append(
        output,
        "ID   Filename                       Bytes       Terms      Unique\n"
    );

    for (int i = 0; i < documents.count; i++) {
        g_string_append_printf(
            output,
            "%-4d %-30.30s %-11zu %-10zu %zu\n",
            doc_stats[i].id,
            doc_stats[i].filename,
            doc_stats[i].bytes,
            doc_stats[i].total_terms,
            doc_stats[i].unique_terms
        );
    }

    gtk_label_set_text(gui_stats_result_label, output->str);
    gtk_label_set_text(
        gui_status_label,
        "Status: Statistics calculated successfully"
    );

    g_string_free(output, TRUE);
    free(doc_stats);
}

/* Run a query against the inverted index and display ranked results. */
static void on_search_clicked(GtkButton *button, gpointer user_data)
{
    GtkEntry *search_entry = GTK_ENTRY(user_data);
    const char *query = gtk_editable_get_text(GTK_EDITABLE(search_entry));
    int result_count;
    GString *output;
    gint64 search_start;

    (void)button;

    if (documents.count == 0) {
        gtk_label_set_text(
            gui_search_results_label,
            "Please load documents before searching."
        );
        gtk_label_set_text(
            gui_status_label,
            "Status: Search unavailable — no documents loaded"
        );
        return;
    }

    if (!index_built) {
        gtk_label_set_text(
            gui_search_results_label,
            "Please build the inverted index before searching."
        );
        gtk_label_set_text(
            gui_status_label,
            "Status: Search unavailable — index not built"
        );
        return;
    }

    if (query == NULL || query[0] == '\0') {
        gtk_label_set_text(
            gui_search_results_label,
            "Enter a search query first."
        );
        gtk_label_set_text(gui_status_label, "Status: Empty search query");
        return;
    }

    search_start = g_get_monotonic_time();
    result_count = execute_query(
        query,
        &documents,
        index_head,
        TOP_K,
        &search_results
    );

    last_search_elapsed_ms = (g_get_monotonic_time() - search_start) / 1000.0;

    if (result_count < 0) {
        gtk_label_set_text(
            gui_search_results_label,
            "The search could not be completed. Please check the query and try again."
        );
        gtk_label_set_text(gui_status_label, "Status: Search failed");
        return;
    }

    g_strlcpy(last_search_query, query, sizeof(last_search_query));
    output = g_string_new(NULL);

    if (result_count == 0) {
        g_string_append(output, "No matching documents found.");
        gtk_label_set_text(gui_status_label, "Status: Search completed — no matches");
    } else {
        g_string_append_printf(
            output,
            "Found %d matching document(s). Showing up to %d results.\n\n",
            result_count,
            TOP_K
        );

        for (int i = 0; i < search_results.count; i++) {
            const SearchHit *hit = &search_results.items[i];

            g_string_append_printf(
                output,
                "%d. %s\n"
                "   Document ID: %d\n"
                "   Score: %d\n"
                "   Matched terms: %s\n\n",
                i + 1,
                hit->filename,
                hit->doc_id,
                hit->score,
                hit->matched_terms[0] != '\0'
                    ? hit->matched_terms
                    : "(none)"
            );
        }

        gtk_label_set_text(gui_status_label, "Status: Search completed");
    }

    gtk_label_set_text(gui_search_results_label, output->str);
    g_string_free(output, TRUE);
}


/* Display the documents currently stored in the in-memory collection. */
static void on_refresh_documents_clicked(GtkButton *button, gpointer user_data)
{
    GString *output;

    (void)button;
    (void)user_data;

    if (documents.count == 0) {
        gtk_label_set_text(
            gui_documents_result_label,
            "No documents are loaded. Use Load Documents first."
        );
        gtk_label_set_text(
            gui_status_label,
            "Status: No documents available to display"
        );
        return;
    }

    output = g_string_new(NULL);

    g_string_append_printf(
        output,
        "LOADED DOCUMENTS: %d\n\n",
        documents.count
    );

    for (int i = 0; i < documents.count; i++) {
        const Document *doc = &documents.items[i];
        size_t text_length = doc->raw_text != NULL
            ? strlen(doc->raw_text)
            : 0;

        g_string_append_printf(
            output,
            "Document ID: %d\n"
            "Filename: %s\n"
            "Content: %s\n"
            "Text size: %zu bytes\n"
            "----------------------------------------\n",
            doc->doc_id,
            doc->filename,
            (doc->is_empty || text_length == 0) ? "Empty" : "Contains text",
            text_length
        );
    }

    gtk_label_set_text(gui_documents_result_label, output->str);
    gtk_label_set_text(
        gui_status_label,
        "Status: Document collection displayed"
    );

    g_string_free(output, TRUE);
}


/* Export collection/index statistics and the latest search results. */
static void on_save_report_clicked(GtkButton *button, gpointer user_data)
{
    DocStats *doc_stats;
    IndexStats index_stats;
    SearchResult *report_results = NULL;
    size_t report_result_count = 0;
    int txt_saved;
    int csv_saved = 0;

    (void)button;
    (void)user_data;

    if (documents.count == 0) {
        gtk_label_set_text(
            gui_report_result_label,
            "Load documents before generating a report."
        );
        gtk_label_set_text(gui_status_label, "Status: Report generation unavailable");
        return;
    }

    if (!index_built) {
        gtk_label_set_text(
            gui_report_result_label,
            "Build the inverted index before generating a report."
        );
        gtk_label_set_text(gui_status_label, "Status: Build the index first");
        return;
    }

    doc_stats = create_doc_stats(&documents, index_head);
    if (doc_stats == NULL) {
        gtk_label_set_text(
            gui_report_result_label,
            "Could not prepare document statistics. No report was saved."
        );
        gtk_label_set_text(gui_status_label, "Status: Report generation failed");
        return;
    }

    create_index_stats(index_head, &index_stats);

    if (search_results.count > 0 && last_search_query[0] != '\0') {
        report_results = calloc((size_t)search_results.count, sizeof(SearchResult));
        if (report_results == NULL) {
            free(doc_stats);
            gtk_label_set_text(
                gui_report_result_label,
                "Not enough memory to prepare the search-results export."
            );
            gtk_label_set_text(gui_status_label, "Status: Report generation failed");
            return;
        }

        report_result_count = (size_t)search_results.count;

        for (size_t i = 0; i < report_result_count; i++) {
            const SearchHit *hit = &search_results.items[i];

            report_results[i].doc_id = hit->doc_id;
            g_strlcpy(
                report_results[i].filename,
                hit->filename,
                sizeof(report_results[i].filename)
            );
            report_results[i].score = (double)hit->score;
            g_strlcpy(
                report_results[i].matched_terms,
                hit->matched_terms,
                sizeof(report_results[i].matched_terms)
            );
        }
    }

    txt_saved = save_report_txt(
        "report.txt",
        doc_stats,
        (size_t)documents.count,
        &index_stats,
        last_search_query[0] != '\0' ? last_search_query : NULL,
        report_results,
        report_result_count,
        last_search_elapsed_ms
    );

    if (last_search_query[0] != '\0') {
        csv_saved = save_results_csv(
            "search_results.csv",
            last_search_query,
            report_results,
            report_result_count
        );
    }

    free(report_results);
    free(doc_stats);

    if (txt_saved && (last_search_query[0] == '\0' || csv_saved)) {
        gtk_label_set_text(
            gui_report_result_label,
            last_search_query[0] != '\0'
                ? "Reports saved successfully:\n- report.txt (collection, index, document and latest search summary)\n- search_results.csv (latest ranked search results)"
                : "Report saved successfully:\n- report.txt (collection, index and per-document statistics)\n\nRun a search first if you also want a search-results CSV export."
        );
        gtk_label_set_text(gui_status_label, "Status: Report files saved successfully");
    } else {
        gtk_label_set_text(
            gui_report_result_label,
            txt_saved
                ? "report.txt was saved, but search_results.csv could not be saved."
                : "Could not save report.txt. Check the application's working directory and write permissions."
        );
        gtk_label_set_text(gui_status_label, "Status: One or more report exports failed");
    }
}

/* Create a simple page with a title and description. */
static GtkWidget *create_placeholder_page(
    const char *title,
    const char *description)
{
    GtkWidget *page;
    GtkWidget *heading;
    GtkWidget *text;

    page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);

    gtk_widget_set_margin_start(page, 25);
    gtk_widget_set_margin_end(page, 25);
    gtk_widget_set_margin_top(page, 25);
    gtk_widget_set_margin_bottom(page, 20);

    heading = gtk_label_new(title);
    gtk_widget_add_css_class(heading, "page-title");
    gtk_label_set_xalign(GTK_LABEL(heading), 0.0);

    text = gtk_label_new(description);
    gtk_widget_add_css_class(text, "description");
    gtk_label_set_xalign(GTK_LABEL(text), 0.0);

    gtk_box_append(GTK_BOX(page), heading);
    gtk_box_append(GTK_BOX(page), text);

    return page;
}

/* Create the main application window. */
static void activate(GtkApplication *app, gpointer user_data)
{
    GtkWidget *window;
    GtkWidget *main_box;
    GtkWidget *header;
    GtkWidget *body;
    GtkWidget *sidebar;
    GtkWidget *page_stack;
    GtkWidget *status_bar;

    GtkWidget *app_title;
    GtkWidget *header_label;

    GtkWidget *sidebar_title;
    GtkWidget *load_button;
    GtkWidget *index_button;
    GtkWidget *stats_button;
    GtkWidget *search_button;
    GtkWidget *documents_button;
    GtkWidget *report_button;

    GtkWidget *search_page;
    GtkWidget *load_page;
    GtkWidget *load_page_title;
    GtkWidget *load_page_description;
    GtkWidget *load_action_button;
    GtkWidget *index_page;
    GtkWidget *index_page_title;
    GtkWidget *index_page_description;
    GtkWidget *index_action_button;
    GtkWidget *stats_page;
    GtkWidget *stats_page_title;
    GtkWidget *stats_page_description;
    GtkWidget *stats_action_button;
    GtkWidget *stats_scroll;
    GtkWidget *documents_page;
    GtkWidget *documents_page_title;
    GtkWidget *documents_page_description;
    GtkWidget *documents_refresh_button;
    GtkWidget *documents_scroll;
    GtkWidget *report_page;
    GtkWidget *report_page_title;
    GtkWidget *report_page_description;
    GtkWidget *report_action_button;
    GtkWidget *page_title;
    GtkWidget *description;
    GtkWidget *search_box;
    GtkWidget *search_entry;
    GtkWidget *search_submit;
    GtkWidget *results_title;
    GtkWidget *results_area;
    GtkWidget *results_label;

    GtkWidget *status_label;

    (void)user_data;

    apply_css();

    /* Main window. */
    window = gtk_application_window_new(app);
    gtk_window_set_title(
        GTK_WINDOW(window),
        "Document Retrieval System"
    );
    gtk_window_set_default_size(GTK_WINDOW(window), 1000, 650);

    /* Main vertical container. */
    main_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_window_set_child(GTK_WINDOW(window), main_box);

    /* Header. */
    header = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    gtk_widget_add_css_class(header, "app-header");

    app_title = gtk_label_new("Document Retrieval System");
    gtk_widget_add_css_class(app_title, "app-title");
    gtk_widget_set_hexpand(app_title, TRUE);
    gtk_label_set_xalign(GTK_LABEL(app_title), 0.0);

    header_label = gtk_label_new("GTK 4 Application");
    gtk_widget_add_css_class(header_label, "header-label");

    gtk_box_append(GTK_BOX(header), app_title);
    gtk_box_append(GTK_BOX(header), header_label);
    gtk_box_append(GTK_BOX(main_box), header);

    /* Main body: sidebar and page stack. */
    body = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_set_vexpand(body, TRUE);
    gtk_box_append(GTK_BOX(main_box), body);

    /* Sidebar. */
    sidebar = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_widget_add_css_class(sidebar, "sidebar");
    gtk_widget_set_size_request(sidebar, 210, -1);

    sidebar_title = gtk_label_new("NAVIGATION");
    gtk_widget_add_css_class(sidebar_title, "sidebar-title");
    gtk_label_set_xalign(GTK_LABEL(sidebar_title), 0.0);

    load_button = gtk_button_new_with_label("Load Documents");
    index_button = gtk_button_new_with_label("Build Index");
    stats_button = gtk_button_new_with_label("Statistics");
    search_button = gtk_button_new_with_label("Search");
    documents_button = gtk_button_new_with_label("View Documents");
    report_button = gtk_button_new_with_label("Save Report");

    gtk_widget_add_css_class(load_button, "nav-button");
    gtk_widget_add_css_class(index_button, "nav-button");
    gtk_widget_add_css_class(stats_button, "nav-button");
    gtk_widget_add_css_class(search_button, "nav-button");
    gtk_widget_add_css_class(documents_button, "nav-button");
    gtk_widget_add_css_class(report_button, "nav-button");

    gtk_box_append(GTK_BOX(sidebar), sidebar_title);
    gtk_box_append(GTK_BOX(sidebar), load_button);
    gtk_box_append(GTK_BOX(sidebar), index_button);
    gtk_box_append(GTK_BOX(sidebar), stats_button);
    gtk_box_append(GTK_BOX(sidebar), search_button);
    gtk_box_append(GTK_BOX(sidebar), documents_button);
    gtk_box_append(GTK_BOX(sidebar), report_button);

    gtk_box_append(GTK_BOX(body), sidebar);

    /* Stack holds the six pages; only one is visible at a time. */
    page_stack = gtk_stack_new();
    gtk_widget_set_hexpand(page_stack, TRUE);
    gtk_widget_set_vexpand(page_stack, TRUE);

    /* Search page. */
    search_page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    gtk_widget_add_css_class(search_page, "content-area");

    page_title = gtk_label_new("Document Search");
    gtk_widget_add_css_class(page_title, "page-title");
    gtk_label_set_xalign(GTK_LABEL(page_title), 0.0);

    description = gtk_label_new(
        "Enter keywords to search your document collection."
    );
    gtk_widget_add_css_class(description, "description");
    gtk_label_set_xalign(GTK_LABEL(description), 0.0);

    gtk_box_append(GTK_BOX(search_page), page_title);
    gtk_box_append(GTK_BOX(search_page), description);

    /* Search input row. */
    search_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);

    search_entry = gtk_entry_new();
    gtk_widget_add_css_class(search_entry, "search-entry");
    gtk_entry_set_placeholder_text(
        GTK_ENTRY(search_entry),
        "Enter your search query..."
    );
    gtk_widget_set_hexpand(search_entry, TRUE);

    search_submit = gtk_button_new_with_label("Search");
    gtk_widget_add_css_class(search_submit, "primary-button");

    gtk_box_append(GTK_BOX(search_box), search_entry);
    gtk_box_append(GTK_BOX(search_box), search_submit);

    g_signal_connect(
        search_submit,
        "clicked",
        G_CALLBACK(on_search_clicked),
        search_entry
    );

    g_signal_connect(
        search_entry,
        "activate",
        G_CALLBACK(on_search_clicked),
        search_entry
    );
    gtk_box_append(GTK_BOX(search_page), search_box);

    /* Search results area. */
    results_title = gtk_label_new("Search Results");
    gtk_widget_add_css_class(results_title, "results-title");
    gtk_label_set_xalign(GTK_LABEL(results_title), 0.0);

    results_area = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_widget_add_css_class(results_area, "results-area");
    gtk_widget_set_vexpand(results_area, TRUE);

    results_label = gtk_label_new(
        "Search results will appear here."
    );
    gtk_widget_add_css_class(results_label, "results-label");
    gtk_label_set_xalign(GTK_LABEL(results_label), 0.0);
    gtk_label_set_yalign(GTK_LABEL(results_label), 0.0);
    gtk_label_set_wrap(GTK_LABEL(results_label), TRUE);
    gtk_label_set_selectable(GTK_LABEL(results_label), TRUE);
    gui_search_results_label = GTK_LABEL(results_label);

    gtk_box_append(GTK_BOX(results_area), results_label);
    gtk_box_append(GTK_BOX(search_page), results_title);
    gtk_box_append(GTK_BOX(search_page), results_area);

    gtk_stack_add_named(
        GTK_STACK(page_stack),
        search_page,
        "search"
    );

    /* Load Documents page. */
    load_page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    gtk_widget_add_css_class(load_page, "content-area");

    load_page_title = gtk_label_new("Load Documents");
    gtk_widget_add_css_class(load_page_title, "page-title");
    gtk_label_set_xalign(GTK_LABEL(load_page_title), 0.0);

    load_page_description = gtk_label_new(
        "Load .txt files from the sample_docs folder."
    );
    gtk_widget_add_css_class(load_page_description, "description");
    gtk_label_set_xalign(GTK_LABEL(load_page_description), 0.0);

    load_action_button = gtk_button_new_with_label("Load Document Collection");
    gtk_widget_add_css_class(load_action_button, "primary-button");
    gtk_widget_set_halign(load_action_button, GTK_ALIGN_START);

    gui_load_result_label = GTK_LABEL(
        gtk_label_new("No documents loaded yet.")
    );
    gtk_label_set_xalign(gui_load_result_label, 0.0);
    gtk_label_set_yalign(gui_load_result_label, 0.0);
    gtk_label_set_wrap(gui_load_result_label, TRUE);

    gtk_box_append(GTK_BOX(load_page), load_page_title);
    gtk_box_append(GTK_BOX(load_page), load_page_description);
    gtk_box_append(GTK_BOX(load_page), load_action_button);
    gtk_box_append(GTK_BOX(load_page), GTK_WIDGET(gui_load_result_label));

    gtk_stack_add_named(GTK_STACK(page_stack), load_page, "load");

    g_signal_connect(
        load_action_button,
        "clicked",
        G_CALLBACK(on_load_documents_clicked),
        NULL
    );

    /* Build Index page. */
    index_page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    gtk_widget_add_css_class(index_page, "content-area");

    index_page_title = gtk_label_new("Build Inverted Index");
    gtk_widget_add_css_class(index_page_title, "page-title");
    gtk_label_set_xalign(GTK_LABEL(index_page_title), 0.0);

    index_page_description = gtk_label_new(
        "Construct the inverted index using the loaded document collection."
    );
    gtk_widget_add_css_class(index_page_description, "description");
    gtk_label_set_xalign(GTK_LABEL(index_page_description), 0.0);
    gtk_label_set_wrap(GTK_LABEL(index_page_description), TRUE);

    index_action_button = gtk_button_new_with_label("Build Index");
    gtk_widget_add_css_class(index_action_button, "primary-button");
    gtk_widget_set_halign(index_action_button, GTK_ALIGN_START);

    gui_index_result_label = GTK_LABEL(
        gtk_label_new("The inverted index has not been built yet.")
    );
    gtk_label_set_xalign(gui_index_result_label, 0.0);
    gtk_label_set_yalign(gui_index_result_label, 0.0);
    gtk_label_set_wrap(gui_index_result_label, TRUE);

    gtk_box_append(GTK_BOX(index_page), index_page_title);
    gtk_box_append(GTK_BOX(index_page), index_page_description);
    gtk_box_append(GTK_BOX(index_page), index_action_button);
    gtk_box_append(GTK_BOX(index_page), GTK_WIDGET(gui_index_result_label));

    gtk_stack_add_named(GTK_STACK(page_stack), index_page, "index");

    g_signal_connect(
        index_action_button,
        "clicked",
        G_CALLBACK(on_build_index_clicked),
        NULL
    );

    /* Statistics page. */
    stats_page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    gtk_widget_add_css_class(stats_page, "content-area");

    stats_page_title = gtk_label_new("Document and Index Statistics");
    gtk_widget_add_css_class(stats_page_title, "page-title");
    gtk_label_set_xalign(GTK_LABEL(stats_page_title), 0.0);

    stats_page_description = gtk_label_new(
        "View collection-level, inverted-index and per-document statistics."
    );
    gtk_widget_add_css_class(stats_page_description, "description");
    gtk_label_set_xalign(GTK_LABEL(stats_page_description), 0.0);
    gtk_label_set_wrap(GTK_LABEL(stats_page_description), TRUE);

    stats_action_button = gtk_button_new_with_label("Refresh Statistics");
    gtk_widget_add_css_class(stats_action_button, "primary-button");
    gtk_widget_set_halign(stats_action_button, GTK_ALIGN_START);

    stats_scroll = gtk_scrolled_window_new();
    gtk_widget_set_vexpand(stats_scroll, TRUE);
    gtk_scrolled_window_set_policy(
        GTK_SCROLLED_WINDOW(stats_scroll),
        GTK_POLICY_AUTOMATIC,
        GTK_POLICY_AUTOMATIC
    );

    gui_stats_result_label = GTK_LABEL(gtk_label_new(
        "Load documents and build the index, then select Refresh Statistics."
    ));
    gtk_label_set_xalign(gui_stats_result_label, 0.0);
    gtk_label_set_yalign(gui_stats_result_label, 0.0);
    gtk_label_set_selectable(gui_stats_result_label, TRUE);
    gtk_label_set_wrap(gui_stats_result_label, FALSE);

    gtk_scrolled_window_set_child(
        GTK_SCROLLED_WINDOW(stats_scroll),
        GTK_WIDGET(gui_stats_result_label)
    );

    gtk_box_append(GTK_BOX(stats_page), stats_page_title);
    gtk_box_append(GTK_BOX(stats_page), stats_page_description);
    gtk_box_append(GTK_BOX(stats_page), stats_action_button);
    gtk_box_append(GTK_BOX(stats_page), stats_scroll);

    gtk_stack_add_named(GTK_STACK(page_stack), stats_page, "statistics");

    g_signal_connect(
        stats_action_button,
        "clicked",
        G_CALLBACK(on_show_statistics_clicked),
        NULL
    );

    /* View Documents page. */
    documents_page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    gtk_widget_add_css_class(documents_page, "content-area");

    documents_page_title = gtk_label_new("View Loaded Documents");
    gtk_widget_add_css_class(documents_page_title, "page-title");
    gtk_label_set_xalign(GTK_LABEL(documents_page_title), 0.0);

    documents_page_description = gtk_label_new(
        "Inspect the filenames, document IDs and content status of the loaded collection."
    );
    gtk_widget_add_css_class(documents_page_description, "description");
    gtk_label_set_xalign(GTK_LABEL(documents_page_description), 0.0);
    gtk_label_set_wrap(GTK_LABEL(documents_page_description), TRUE);

    documents_refresh_button = gtk_button_new_with_label("Refresh Document List");
    gtk_widget_add_css_class(documents_refresh_button, "primary-button");
    gtk_widget_set_halign(documents_refresh_button, GTK_ALIGN_START);

    documents_scroll = gtk_scrolled_window_new();
    gtk_widget_set_vexpand(documents_scroll, TRUE);
    gtk_scrolled_window_set_policy(
        GTK_SCROLLED_WINDOW(documents_scroll),
        GTK_POLICY_AUTOMATIC,
        GTK_POLICY_AUTOMATIC
    );

    gui_documents_result_label = GTK_LABEL(gtk_label_new(
        "No documents loaded yet. Load the collection, then refresh this page."
    ));
    gtk_label_set_xalign(gui_documents_result_label, 0.0);
    gtk_label_set_yalign(gui_documents_result_label, 0.0);
    gtk_label_set_selectable(gui_documents_result_label, TRUE);
    gtk_label_set_wrap(gui_documents_result_label, FALSE);

    gtk_scrolled_window_set_child(
        GTK_SCROLLED_WINDOW(documents_scroll),
        GTK_WIDGET(gui_documents_result_label)
    );

    gtk_box_append(GTK_BOX(documents_page), documents_page_title);
    gtk_box_append(GTK_BOX(documents_page), documents_page_description);
    gtk_box_append(GTK_BOX(documents_page), documents_refresh_button);
    gtk_box_append(GTK_BOX(documents_page), documents_scroll);

    gtk_stack_add_named(GTK_STACK(page_stack), documents_page, "documents");

    g_signal_connect(
        documents_refresh_button,
        "clicked",
        G_CALLBACK(on_refresh_documents_clicked),
        NULL
    );

    /* Save Report page. */
    report_page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    gtk_widget_add_css_class(report_page, "content-area");

    report_page_title = gtk_label_new("Save Reports");
    gtk_widget_add_css_class(report_page_title, "page-title");
    gtk_label_set_xalign(GTK_LABEL(report_page_title), 0.0);

    report_page_description = gtk_label_new(
        "Export collection, index and per-document statistics. If you have searched, the latest query and ranked results are included as well."
    );
    gtk_widget_add_css_class(report_page_description, "description");
    gtk_label_set_xalign(GTK_LABEL(report_page_description), 0.0);
    gtk_label_set_wrap(GTK_LABEL(report_page_description), TRUE);

    report_action_button = gtk_button_new_with_label("Generate and Save Reports");
    gtk_widget_add_css_class(report_action_button, "primary-button");
    gtk_widget_set_halign(report_action_button, GTK_ALIGN_START);

    gui_report_result_label = GTK_LABEL(gtk_label_new(
        "Load documents and build the index before generating reports."
    ));
    gtk_label_set_xalign(gui_report_result_label, 0.0);
    gtk_label_set_yalign(gui_report_result_label, 0.0);
    gtk_label_set_wrap(gui_report_result_label, TRUE);
    gtk_label_set_selectable(gui_report_result_label, TRUE);

    gtk_box_append(GTK_BOX(report_page), report_page_title);
    gtk_box_append(GTK_BOX(report_page), report_page_description);
    gtk_box_append(GTK_BOX(report_page), report_action_button);
    gtk_box_append(GTK_BOX(report_page), GTK_WIDGET(gui_report_result_label));

    gtk_stack_add_named(GTK_STACK(page_stack), report_page, "report");

    g_signal_connect(
        report_action_button,
        "clicked",
        G_CALLBACK(on_save_report_clicked),
        NULL
    );

    /* Associate each navigation button with its page. */
    g_object_set_data(G_OBJECT(load_button), "page-name", "load");
    g_object_set_data(G_OBJECT(index_button), "page-name", "index");
    g_object_set_data(G_OBJECT(stats_button), "page-name", "statistics");
    g_object_set_data(G_OBJECT(search_button), "page-name", "search");
    g_object_set_data(G_OBJECT(documents_button), "page-name", "documents");
    g_object_set_data(G_OBJECT(report_button), "page-name", "report");

    /* Connect button clicks to the navigation callback. */
    g_signal_connect(
        load_button, "clicked",
        G_CALLBACK(on_nav_button_clicked), page_stack
    );
    g_signal_connect(
        index_button, "clicked",
        G_CALLBACK(on_nav_button_clicked), page_stack
    );
    g_signal_connect(
        stats_button, "clicked",
        G_CALLBACK(on_nav_button_clicked), page_stack
    );
    g_signal_connect(
        search_button, "clicked",
        G_CALLBACK(on_nav_button_clicked), page_stack
    );
    g_signal_connect(
        documents_button, "clicked",
        G_CALLBACK(on_nav_button_clicked), page_stack
    );
    g_signal_connect(
        report_button, "clicked",
        G_CALLBACK(on_nav_button_clicked), page_stack
    );

    /* Show Search page when the application first opens. */
    gtk_stack_set_visible_child_name(
        GTK_STACK(page_stack),
        "search"
    );

    gtk_box_append(GTK_BOX(body), page_stack);

    /* Bottom status bar. */
    status_bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    gtk_widget_add_css_class(status_bar, "status-bar");

    status_label = gtk_label_new("Status: Ready");
    gtk_widget_add_css_class(status_label, "status-label");
    gtk_label_set_xalign(GTK_LABEL(status_label), 0.0);
    gui_status_label = GTK_LABEL(status_label);

    gtk_box_append(GTK_BOX(status_bar), status_label);
    gtk_box_append(GTK_BOX(main_box), status_bar);

    gtk_window_present(GTK_WINDOW(window));
}

/* Program entry point. */
int main(int argc, char **argv)
{
    GtkApplication *app;
    int status;

    init_doc_collection(&documents);

    app = gtk_application_new(
        "com.example.documentretrieval",
        G_APPLICATION_FLAGS_NONE
    );

    g_signal_connect(
        app,
        "activate",
        G_CALLBACK(activate),
        NULL
    );

    status = g_application_run(
        G_APPLICATION(app),
        argc,
        argv
    );

    g_object_unref(app);
    free_search_results(&search_results);
    free_index(index_head);
    free_doc_collection(&documents);

    return status;
}
