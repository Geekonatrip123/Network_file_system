#include "nheaders.h"
#include <string.h>

const int base = 257;

typedef struct hash_node {
    f_info *file;
    struct hash_node *next;
    int count;
} hash_node;

hash_node *hash_table[HASH_SIZE]; // hash table
extern tree * file_tree;

int hash_name(char *name) {
    int hash = 0;
    for (int i = 0; i < strlen(name); ++i)
        hash = (hash * base + name[i]) % HASH_SIZE;
    return hash;
}

void recalibrate_count(int hash) {
    hash_node *cur = hash_table[hash];
    int total = 0;
    while (cur != NULL) {
        total++;
        cur = cur->next;
    }
    cur = hash_table[hash];
    while (cur != NULL) {
        cur->count = total--;
        cur = cur->next;
    }
}

void put_at_first(hash_node *node) {
    if (node == NULL)
        return;
    int hash = hash_name(node->file->pname);
    if (hash_table[hash] == node)
        return;
    hash_node *prev = NULL;
    hash_node *cur = hash_table[hash];
    while (cur != node) {
        prev = cur;
        cur = cur->next;
    }
    prev->next = cur->next;
    cur->next = hash_table[hash];
    hash_table[hash] = cur;
    cur = hash_table[hash];
    recalibrate_count(hash);
}

f_info *get_file_pointer(char *name) {
    int hash = hash_name(name);
    hash_node *cur = hash_table[hash];
    hash_node *to_send = NULL;
    while (cur != NULL) {
        if (strcmp(cur->file->pname, name) == 0) {
            to_send = cur;
            break;
        }
        cur = cur->next;
    }
    if(to_send)
    {
        put_at_first(to_send);
        return to_send->file;
    }
    printf("File not hashed\nSearching in tree..\n");
    f_info * fp = get_from_tree(name, file_tree);
    printf("fp: %p\n", fp);
    if (fp == NULL)
        return NULL;
    if (fp != NULL) {
        hash_node *new_node = (hash_node *)malloc(sizeof(hash_node));
        new_node->file = fp;
        new_node->next = hash_table[hash];
        new_node->count = new_node->next == NULL ? 1 : new_node->next->count + 1;
        hash_table[hash] = new_node;
    }
    if (hash_table[hash]->count > HASH_COUNT) {
        hash_node *prev = NULL;
        hash_node *cur = hash_table[hash];
        while (cur->next != NULL) {
            prev = cur;
            cur = cur->next;
        }
        prev->next = NULL;
        free(cur);
        recalibrate_count(hash);
    }
    return fp;
}

