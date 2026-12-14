#ifndef INVERTED_INDEX_H
#define INVERTED_INDEX_H

#include "Tokenizer.h"

#define MAX_DOCS 10
#define WORD_LEN MAX_TOKEN_LEN // Equates word length to max token length, so it is standardized
#define FILE_NAME_LEN 100

// Create struct posting for each word
typedef struct Posting {
    int doc_id;
    int frequency;
    struct Posting *next;
} Posting;

// Create struct term which contains one unique word and the word's posting 
typedef struct Term {
    char word[WORD_LEN];
    Posting *postings;
    struct Term *next;
} Term;

//Function prototype
int index_document(const char *raw_text, int doc_id, Term **index);
void free_index(Term *index);

//char filename[FILE_NAME_LEN]; // Why use this one though

#endif