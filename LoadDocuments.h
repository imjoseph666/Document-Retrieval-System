#ifndef LOAD_DOCUMENTS_H
#define LOAD_DOCUMENTS_H

#define MAX_FILENAME_LEN 128
#define MAX_PATH_LEN     512

typedef struct {
    int doc_id;                 //numeric id (0,1,2,3,.......)
    char filename[MAX_FILENAME_LEN];
    char *raw_text;             //pointer
    int is_empty;               //flag set to 1 if files = zero bytes ; else set to 0
} Document;

typedef struct {
    Document *items;       //
    int count;         //count document
    int capacity;        // amount of allocated documents
} DocumentCollection;

void init_doc_collection(DocumentCollection *col);

int load_doc(Document *doc, int id,
             const char *display_name, const char *full_path);

int load_docs_from_folder(DocumentCollection *col,
                          const char *folder_path, int start_id);

void free_doc_collection(DocumentCollection *col);

#endif