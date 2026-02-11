#ifndef __HEADER_H__
#define __HEADER_H__
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <stdbool.h>
#include <pthread.h>
#include <fcntl.h>
#include <math.h>
#include <strings.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <sys/times.h>
#include <dirent.h>
#include <semaphore.h>
#include "../common/headers.h"



#define SERVER DISCONNECTED 105
#define Connection error: 101 
#define SUCCESS 0
#define PATH_NOT_FOUND 201
#define CMD_NOT_FOUND 202
#define TRNSFR_ERROR 203
#define TRNSFR_IN_PROGRESS 0
#define REQ_FWD_ERROR 204
#define REQ_FWD_SUCCESS 0
#define MOUNT_DEL 205
#define FAILED 1

#define MAXLINE 1024
#define BUFFSIZE 100
#define ASYNC_THRESHOLD 2000
//#define RECV_ACK_PORT 61001
#define NS_STATUS_PORT 62008
#define NS_PORT 60240 //Naming Server with Client                                                                 // Port where CLients connect
#define SS_NS 8080
#define IP_ADDRESS "10.42.0.67"                                                                  // IP address of the host
          //10.42.0.67                                                             //  maximunm size of any string unless defined specifically
#define MAX_CLIENT 10
#define CHUNK_SIZE 3072



void read_from_ss(int sock);



#define BLK "\e[0;30m"
#define RED "\e[0;31m"
#define GRN "\e[0;32m"
#define YEL "\e[0;33m"
#define BLU "\e[0;34m"
#define MAG "\e[0;35m"
#define CYN "\e[0;36m"
#define WHT "\e[0;37m"

//Regular bold text
#define BBLK "\e[1;30m"
#define BRED "\e[1;31m"
#define BGRN "\e[1;32m"
#define BYEL "\e[1;33m"
#define BBLU "\e[1;34m"
#define BMAG "\e[1;35m"
#define BCYN "\e[1;36m"
#define BWHT "\e[1;37m"

//Regular underline text
#define UBLK "\e[4;30m"
#define URED "\e[4;31m"
#define UGRN "\e[4;32m"
#define UYEL "\e[4;33m"
#define UBLU "\e[4;34m"
#define UMAG "\e[4;35m"
#define UCYN "\e[4;36m"
#define UWHT "\e[4;37m"

//Regular background
#define BLKB "\e[40m"
#define REDB "\e[41m"
#define GRNB "\e[42m"
#define YELB "\e[43m"
#define BLUB "\e[44m"
#define MAGB "\e[45m"
#define CYNB "\e[46m"
#define WHTB "\e[47m"

//High intensty background 
#define BLKHB "\e[0;100m"
#define REDHB "\e[0;101m"
#define GRNHB "\e[0;102m"
#define YELHB "\e[0;103m"
#define BLUHB "\e[0;104m"
#define MAGHB "\e[0;105m"
#define CYNHB "\e[0;106m"
#define WHTHB "\e[0;107m"

//High intensty text
#define HBLK "\e[0;90m"
#define HRED "\e[0;91m"
#define HGRN "\e[0;92m"
#define HYEL "\e[0;93m"
#define HBLU "\e[0;94m"
#define HMAG "\e[0;95m"
#define HCYN "\e[0;96m"
#define HWHT "\e[0;97m"

//Bold high intensity text
#define BHBLK "\e[1;90m"
#define BHRED "\e[1;91m"
#define BHGRN "\e[1;92m"
#define BHYEL "\e[1;93m"
#define BHBLU "\e[1;94m"
#define BHMAG "\e[1;95m"
#define BHCYN "\e[1;96m"
#define BHWHT "\e[1;97m"

//Reset
#define reset "\e[0m"
#define CRESET "\e[0m"
#define COLOR_RESET "\e[0m"
typedef struct {
    // REQUEST req;
    char saveptr[MAX_BUFFER];
    char path[MAX_BUFFER];
    int sock_ss;
} async_write_data;
#endif
