#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include <string.h>
#include <sys/stat.h>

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

int load_doc(Document *doc, int id,
             const char *display_name, const char *full_path) {
    if (!doc || !full_path) return 0;

    doc->doc_id = id;
    doc->raw_text = NULL;
    doc->is_empty = 1;
    snprintf(doc->filename, sizeof(doc->filename), "%s",
             display_name ? display_name : "unknown.txt");

    FILE *fp = fopen(full_path, "rb");
    if (!fp) return 0;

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
        return 0;
    }

    size_t n = fread(doc->raw_text, 1, (size_t)sz, fp);
    if (ferror(fp)) {
        free(doc->raw_text);
        doc->raw_text = NULL;
        fclose(fp);
        return 0;
    }

    doc->raw_text[n] = '\0';
    doc->is_empty = (n == 0);
    fclose(fp);
    return 1;
}

static int reserve_document_slot(DocumentCollection *col) {
    if (col->count < col->capacity) return 1;

    int new_cap = (col->capacity == 0) ? 8 : col->capacity * 2;
    if (new_cap < col->capacity) return 0;

    Document *grown = realloc(col->items, (size_t)new_cap * sizeof(Document));
    if (!grown) return 0;

    col->items = grown;
    col->capacity = new_cap;
    return 1;
}

/* Recursively scan current_dir; relative_dir is relative to the root folder. */
static int scan_directory(DocumentCollection *col,
                          const char *current_dir,
                          const char *relative_dir) {
    DIR *dir = opendir(current_dir);
    if (!dir) return 0;

    int loaded = 0;
    struct dirent *entry;

    while ((entry = readdir(dir)) != NULL) {
        if (strcmp(entry->d_name, ".") == 0 ||
            strcmp(entry->d_name, "..") == 0) {
            continue;
        }

        char full_path[MAX_PATH_LEN];
        char relative_path[MAX_FILENAME_LEN];

        int n = snprintf(full_path, sizeof(full_path), "%s/%s",
                         current_dir, entry->d_name);
        if (n < 0 || n >= (int)sizeof(full_path)) continue;

        struct stat info;
        if (stat(full_path, &info) != 0) continue;

        if (S_ISDIR(info.st_mode)) {
            n = (relative_dir[0] == '\0')
                ? snprintf(relative_path, sizeof(relative_path), "%s",
                           entry->d_name)
                : snprintf(relative_path, sizeof(relative_path), "%s/%s",
                           relative_dir, entry->d_name);

            if (n < 0 || n >= (int)sizeof(relative_path)) continue;
            loaded += scan_directory(col, full_path, relative_path);
            continue;
        }

        if (!S_ISREG(info.st_mode) || !has_txt_extension(entry->d_name)) {
            continue;
        }

        n = (relative_dir[0] == '\0')
            ? snprintf(relative_path, sizeof(relative_path), "%s",
                       entry->d_name)
            : snprintf(relative_path, sizeof(relative_path), "%s/%s",
                       relative_dir, entry->d_name);

        if (n < 0 || n >= (int)sizeof(relative_path)) continue;
        if (!reserve_document_slot(col)) {
            closedir(dir);
            return loaded;
        }

        Document temp;
        if (load_doc(&temp, 0, relative_path, full_path)) {
            col->items[col->count++] = temp;
            loaded++;
        }
    }

    closedir(dir);
    return loaded;
}

int load_docs_from_folder(DocumentCollection *col,
                          const char *folder_path, int start_id) {
    if (!col || !folder_path) return 0;

    int initial_count = col->count;
    int loaded_this_call = scan_directory(col, folder_path, "");

    if (loaded_this_call > 1) {
        qsort(col->items + initial_count, (size_t)loaded_this_call,
              sizeof(Document), compare_documents_by_filename);
    }

    for (int i = 0; i < loaded_this_call; i++) {
        col->items[initial_count + i].doc_id = start_id + i;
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
    printf("Loaded %d document(s) from '%s' and its subfolders.\\n",
           loaded, folder);

    for (int i = 0; i < docs.count; i++) {
        printf("ID: %d | File: %s | Empty: %d | Bytes: %zu\\n",
               docs.items[i].doc_id, docs.items[i].filename,
               docs.items[i].is_empty, strlen(docs.items[i].raw_text));
    }

    free_doc_collection(&docs);
    return 0;
}
#endif
