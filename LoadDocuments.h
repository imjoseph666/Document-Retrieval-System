#ifndef LOAD_DOCUMENTS_H
#define LOAD_DOCUMENTS_H

#define MAX_FILENAME_LEN 512
#define MAX_PATH_LEN     1024

typedef struct {
    int doc_id;
    char filename[MAX_FILENAME_LEN];  /* Relative path from root folder */
    char *raw_text;
    int is_empty;
} Document;

typedef struct {
    Document *items;
    int count;
    int capacity;
} DocumentCollection;

void init_doc_collection(DocumentCollection *col);

int load_doc(Document *doc, int id,
             const char *display_name, const char *full_path);

int load_docs_from_folder(DocumentCollection *col,
                          const char *folder_path, int start_id);

void free_doc_collection(DocumentCollection *col);

#endif
