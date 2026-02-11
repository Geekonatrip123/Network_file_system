#ifndef CMHEADERS_H
#define CMHEADERS_H
#include <limits.h>

#define true 1
#define false 0

#define ASYNC_FF 0
#define SYNC_FF 1

#define ASYNC_SPECIFIER 3

#define TRANS_BUF 1024
#define MAX_COMMAND_ARGUMENTS 3
#define MAX_BUFFER_SIZE 1024
#define MAX_DIR 256
#define MAX_PATHS 256   
#define MAX_LEN 512
#define MAX_BUFFER 1024
#define TIME_BETWEEN_PINGS 5
#define MAX_RETRIES 5

#define READ 1
#define WRITE 2
#define INFO 3
#define CREATE 4
#define DELETE 5
#define COPY 6
#define LIST 8
#define STREAM 9
#define RB 10
#define INTER_FROM 11

#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <stdio.h>
#include <ifaddrs.h>

// CENTRAL FUNCTION FOR RECEIVING
int RECV(int sock, void *str, ssize_t size, int flg);
int recv_file(int sock, char * path);
int send_file(int sock, char * path);

typedef struct FileTrans
{
    int data_len;
    char data[TRANS_BUF];
    int done;
} FileTrans;

typedef struct
{
    char ip[INET_ADDRSTRLEN];

    int nm_port;
    int in_use;
    int sock;

    int c_port;

    int num_files;
    int num_dirs;
    char files[MAX_PATHS][MAX_LEN]; // if needed switch to file struct
    char dirs[MAX_PATHS][MAX_LEN];
} StorageServer;

#define errFile_Not_Found 1
// typedef enum C_COMM
// {
//     READ,
//     WRITE,
//     METADATA,
//     STREAM,
//     DELETE,
//     CREATE,
//     COPY,
//     LIST
// } C_COMM;

typedef enum OP_STATUS
{
    OPDONE = 0,
    OPFAIL = 1,
    OP404,
    OP500
} OP_STATUS;

typedef struct
{
    int CMD;                    // Command type (e.g., 1 for READ, 3 for INFO etc.)
    int FLAGS;                  // Flags to store additional options or configurations
    char path[MAX_LEN];         // Path associated with the request (e.g., file or directory path)
    char path2[MAX_LEN];        // Path associated with the request (e.g., file or directory path)
    char Request_Data[MAX_LEN]; // Data related to the request (e.g., content to write or stream)
    int done;                  // Flag to indicate if the request has been completed (e.g., 1 for done, 0 for pending)
    int write_port;
} REQUEST;

typedef struct
{
    int FLAGS;
    int CMD;
    char Storage_IP[INET_ADDRSTRLEN];
    int Storage_Port;

    char BSS1_IP[INET_ADDRSTRLEN];
    int BSS1_Port;

    char BSS2_IP[INET_ADDRSTRLEN];
    int BSS2_Port;

    int exists[2];

    int Error_Code;

    char Response_Data[MAX_BUFFER];

    int data_length;

    int done;
} RESPONSE;

// ss
struct file_info
{
    char path[MAX_LEN];
    char fileName[MAX_LEN];
    char permissions[10];
    size_t size;
    time_t lastAccessTime;
    time_t lastModifiedTime;
};

struct dir_info
{
    char path[MAX_LEN];
    char permissions[10];
    time_t lastAccessTime;
    time_t lastModifiedTime;
};

struct file_ll_node
{
    char path[PATH_MAX];
    struct file_ll_node *next;
};

struct dir_ll_node
{
    char path[MAX_LEN];
    struct dir_ll_node *next;
};

// ss response

typedef struct CLIENT_ACK
{
    int done;
    char IP[INET_ADDRSTRLEN];
    int port;
    int Error_Code;
} CLIENT_ACK;

int is_valid_pathname(const char *pathname);

// for async write
#define WRT_BUFFER_SIZE 8192 // Define a suitable buffer size

typedef struct
{
    char data[2 * WRT_BUFFER_SIZE];
    size_t length;
} WriteBuffer;


#endif
