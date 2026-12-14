#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include <string.h>

#include "LoadDocuments.h"

void init_doc_collection(DocumentCollection *col) {
    col->items = NULL;
    col->count = 0;
    col->capacity = 0;
}


static int compare_documents_by_filename(const void *left, const void *right) {
    const Document *a = (const Document *)left;
    const Document *b = (const Document *)right;
    return strcmp(a->filename, b->filename);
}

static int has_txt_extension(const char *name) {
    if (!name) return 0;
    size_t len = strlen(name);
    if (len < 4) return 0;
    return name[len - 4] == '.' &&
           tolower((unsigned char)name[len - 3]) == 't' &&
           tolower((unsigned char)name[len - 2]) == 'x' &&
           tolower((unsigned char)name[len - 1]) == 't';
}

/* Loads a single file from full_path into *doc; returns 1 on success, 0 on failure */
int load_doc(Document *doc, int id, const char *display_name, const char *full_path) {
    if (!doc || !full_path) return 0;

    doc->doc_id = id;
    doc->raw_text = NULL;
    doc->is_empty = 1;
    if (display_name) {
        snprintf(doc->filename, sizeof(doc->filename), "%s", display_name);
    } else {
        snprintf(doc->filename, sizeof(doc->filename), "unknown.txt");
    }

    FILE *fp = fopen(full_path, "rb");
    if (!fp) {
        return 0; /* Missing or unreadable file handled safely */
    }

    if (fseek(fp, 0, SEEK_END) != 0) {
        fclose(fp);
        return 0;
    }

    long sz = ftell(fp);
    if (sz < 0) {
        fclose(fp);
        return 0;
    }
    rewind(fp);

    doc->raw_text = malloc((size_t)sz + 1);
    if (!doc->raw_text) {
        fclose(fp);
        return 0; /* Allocation failure handled safely */
    }

    size_t n = fread(doc->raw_text, 1, (size_t)sz, fp);
    if (ferror(fp)) {
        free(doc->raw_text);
        doc->raw_text = NULL;
        fclose(fp);
        return 0;
    }
    doc->raw_text[n] = '\0';
    doc->is_empty = (n == 0) ? 1 : 0;

    fclose(fp);
    return 1;
}

/* Scans a folder for .txt files and loads each into col */
int load_docs_from_folder(DocumentCollection *col, const char *folder_path, int start_id) {
    if (!col || !folder_path) return 0;

    DIR *dir = opendir(folder_path);
    if (!dir) {
        printf("[Part 1] Could not open directory: %s\n", folder_path);
        return 0;
    }

    int next_id = start_id;
    int initial_count = col->count;
    int loaded_this_call = 0;
    struct dirent *entry;

    while ((entry = readdir(dir)) != NULL) {
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) {
            continue;
        }
        if (!has_txt_extension(entry->d_name)) {
            continue;
        }

        char full_path[MAX_PATH_LEN];
        int written = snprintf(full_path, sizeof(full_path), "%s/%s", folder_path, entry->d_name);
        if (written < 0 || written >= (int)sizeof(full_path)) {
            continue;
        }

        if (col->count == col->capacity) {
            int new_cap = (col->capacity == 0) ? 8 : col->capacity * 2;
            Document *grown = realloc(col->items, (size_t)new_cap * sizeof(Document));
            if (!grown) {
                break;
            }
            col->items = grown;
            col->capacity = new_cap;
        }

        Document temp;
        if (load_doc(&temp, next_id, entry->d_name, full_path)) {
            col->items[col->count] = temp;
            col->count++;
            next_id++;
            loaded_this_call++;
        }
    }

    closedir(dir);

    /* Stable filename order gives stable document IDs and tie-breaking. */
    if (loaded_this_call > 1) {
        qsort(col->items + initial_count, (size_t)loaded_this_call,
              sizeof(Document), compare_documents_by_filename);
        for (int i = 0; i < loaded_this_call; i++) {
            col->items[initial_count + i].doc_id = start_id + i;
        }
    }

    return loaded_this_call;
}

void free_doc_collection(DocumentCollection *col) {
    if (!col) return;
    for (int i = 0; i < col->count; i++) {
        free(col->items[i].raw_text);
        col->items[i].raw_text = NULL;
    }
    free(col->items);
    col->items = NULL;
    col->count = 0;
    col->capacity = 0;
}

#ifdef PART1_STANDALONE_MAIN
int main(void) {
    DocumentCollection docs;
    init_doc_collection(&docs);

    const char *folder = "./sample_docs";
    int loaded = load_docs_from_folder(&docs, folder, 1);
    printf("Loaded %d document(s) from '%s'.\n", loaded, folder);

    for (int i = 0; i < docs.count; i++) {
        printf("ID: %d | File: %s | Empty: %d | Bytes: %zu\n",
               docs.items[i].doc_id,
               docs.items[i].filename,
               docs.items[i].is_empty,
               strlen(docs.items[i].raw_text));
    }

    Document missing;
    if (!load_doc(&missing, 999, "missing.txt", "./sample_docs/missing.txt")) {
        printf("Missing file check passed safely (returned 0).\n");
    }

    free_doc_collection(&docs);
    return 0;
}
#endif