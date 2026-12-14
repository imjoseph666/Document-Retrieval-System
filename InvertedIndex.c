#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>

#include "InvertedIndex.h"
#include "Tokenizer.h"

// Find a word in the index, create it if it doesn't exist yet 
static Term *find_or_create_term(Term **head, const char word[]) {
    Term *current;
    current = *head;

    // Use while loop to cycle through every term to find the word
    while (current != NULL) {
        if (strcmp(current->word, word) == 0) {
            return current;
        }

        // Increment current to point to next term
        current = current->next; 
    }

    // The word wasn't found, so create a new term 
    Term *new_term;
    new_term = malloc(sizeof(Term));

    if (new_term == NULL) {
        printf("Memory allocation failed\n");
        return NULL;
    }

    // Insert the word to the newly created term
    strcpy(new_term->word, word);
    new_term->postings = NULL;

    // Add the new term at the beginning of the term list 
    new_term->next = *head;
    *head = new_term;

    return new_term;
}

// Increase a word's frequency in a document or add a new document to a word's posting
static int add_posting(Term *term, int doc_id) {
    Posting *current;
    current = term->postings;

    // Use a while loop to find whether the document 
    // already exists in the posting list of the word
    while (current != NULL) {
        if (current->doc_id == doc_id) {
            if (current->frequency == INT_MAX) {
                return 0;
            }
            current->frequency++;
            return 1;
        }

        // Increment current to point to the next posting
        current = current->next;
    }

    // The document doesn't exist in the posting list, so create a new posting
    Posting *new_posting;
    new_posting = malloc(sizeof(Posting));

    if (new_posting == NULL) {
        return 0;
    }

    new_posting->doc_id = doc_id;
    new_posting->frequency = 1;

    // Add the posting at the beginning of this word's posting list 
    new_posting->next = term->postings;
    term->postings = new_posting;
    return 1;
}

// Read a document and add each word to the index 
// Here we combine it with tokenizer.c and tokenizer.h in "tokenizer_next"
int index_document(const char *raw_text, int doc_id, Term **index) {
    if (raw_text == NULL || index == NULL || doc_id < 0) {
        return 0;
    }

    char word[MAX_TOKEN_LEN];
    const char *cursor = raw_text;

    while (tokenizer_next(&cursor, word, sizeof(word))) {

        Term *term = find_or_create_term(index, word);

        if (term == NULL || !add_posting(term, doc_id)) {
            return 0;
        }
    }
    return 1;
}


// Release all dynamically allocated memory 
void free_index(Term *index) {
    // Free all terms using a while loop
    while (index != NULL) {
        Term *term_to_free;
        term_to_free = index;
        
        Posting *posting;
        posting = index->postings;

        // Free all postings using a while loop
        while (posting != NULL) {
            Posting *posting_to_free;
            posting_to_free = posting;
            
            posting = posting->next;
            free(posting_to_free);
        }

        index = index->next;
        free(term_to_free);
    }
}