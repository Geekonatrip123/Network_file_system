#ifndef NHEADERS_H
#define NHEADERS_H

#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <stdio.h>
#include <ifaddrs.h>
#include <errno.h>
#include "../common/headers.h"
#include <time.h>
#include "colors.h"

// #define MAX_LEN 4096 // max path name length for file
#define HASH_SIZE 786433 // size of hash table
#define HASH_COUNT 20 // number of files stored per hash value
#define MAX_CLIENTS 5
#define MIN_STORAGE_SERVERS 2 // minimum number of storage servers to connect before receiving client requests
#define MAX_STORAGE_SERVERS 15

typedef struct f_info  // stores file/dir info 
{
    int deleted;
    time_t last_modified;
    time_t last_backup;
    int ssid; // stores storage server id
    int bssid_1; // backup server ssid 1
    int bssid_2; // backup server ssid 2
    char pname[MAX_LEN+4]; // path name
    int phash; // hash for pname
    int ftype; // 0 for file, 1 for directory
    pthread_rwlock_t flock; // read-write lock
    struct tree * node; // pointer to node in file tree
} f_info;

typedef struct tree
{
    struct tree * parent; // pointer to parent node
    struct tree * prev; // pointer to previous sibling
    struct tree * next; // pointer to next sibling
    struct tree * child; // pointer to first child in children linked list
    int nchild; // number of children
    int ftype; // file type: 0 for file, 1 for directory
    f_info * file_info; // pointer to file info
} tree;


int hash_name(char *name);
f_info * create_file(char * pathname, int ft);
int init_tree();
f_info * get_from_tree(char * name, tree * dir);
f_info * get_file_pointer(char *name);
// int is_valid_pathname(const char *pathname);
tree * add_child(tree * dir, char * pathname, int ft);
int delete_node(tree * tnode);
void list_dir(tree * tnode, int sock);
int add_path(char *path, int ft);
int list_dfs_dbg(tree * tnode, int sock, int dp, int st);
int first_diff(char * s, char * t);
int copy_nodes(tree * node1, tree * node2);
int create_file_ss(char * path, int ftype);
void a_backup_dfs();

//client stuff
void * client_listener(void * arg);


//storage server stuff

extern pthread_mutex_t storage_lock;
extern pthread_cond_t storage_cond;
extern int num_storage_servers;
extern StorageServer storage_servers[MAX_STORAGE_SERVERS];
extern pthread_t backup_thread;
void *storage_listener(void *arg);
void *backup_handler(void *arg);

//requests
void handle_read(int sock, char *path, int cmd_type);
void handle_write(int sock, char *path);
void handle_create(int sock, char * path, int ftype);
void handle_delete(int sock, char * path);
void handle_list(int sock, char * path);
void handle_copy(int sock, char * path, char * new_path);

//send_ss stuff
int send_ss_delete(char *path, int ssid); // returns 1 if ok
int send_ss_create(char *path, int ssid, int ftype); //returns 1 if ok
int send_ss_inter(char *path, char *path2, int ss1, int ss2); //returns 1 if ok



int allocate_backup_ss_1(int ss);
int allocate_backup_ss_2(int ss, int ss2);

#endif
