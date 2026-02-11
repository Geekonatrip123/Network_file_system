// storage server
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
// #include <netinet/in.h>
#include <arpa/inet.h>
#include <pthread.h>
#include <dirent.h>
#include <sys/stat.h>
#include <errno.h>
#include <limits.h>
#include <fcntl.h>
#include <netdb.h>
#include <signal.h>

#define default_storage_dir "storage" // default storage directory
// #define default_ns_ip "192.168.169.178"   // default naming server ip
#define default_ns_ip "192.168.169.60"   // default naming server ip
// #define default_ns_ip "10.42.0.67" 

#define default_ns_port 8080 // default naming server port
#define MAX_CLIENTS 5

struct stats
{
    int numberOfFiles;
    int numberOfDirectories;
};

