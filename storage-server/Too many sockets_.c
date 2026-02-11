// SS server
// VA

#include "../common/headers.h"
#include "../common/colors.h"
#include "ss.h"

// Global variables
char storage_dir[PATH_MAX];
struct file_ll_node *file_head = NULL;
struct dir_ll_node *dir_head = NULL;
struct stats ss_stats;

int debug = 0;
int auto_mode = 0;
int use_default = 0;

// ip and sockets
int ss_ns_port; // port for naming server connection
int ss_cl_port; // port for client connection

int ss_id;      // unique id assigned by naming server
char ns_ip[16]; // ip of naming server
int ns_port;    // port of naming server

// Socket variables
int socket_ss_initial;                          // Initial socket for storage server
int socket_server_watchdog, socket_ss_watchdog; // watchdog Thread
int socket_server_nm, socket_ss_nm;             // NamingServerConnection Thread
int socket_server_cc, socket_ss_cc;             // ClientConnection Thread

// allow setting of auto, debug and default mode from command line arguments also allow user to specify the storage server directory (optional)
void parse_args(int argc, char *argv[])
{
    for (int i = 1; i < argc; i++)
    {
        if (strcmp(argv[i], "-auto") == 0)
        {
            auto_mode = 1;
        }
        else if (strcmp(argv[i], "-dir") == 0)
        {
            use_default = 1;
            if (i + 1 < argc)
            {
                strcpy(storage_dir, argv[i + 1]);
                i++;
            }
            else
            {
                printf("Error: -dir flag requires a directory path\n");
                exit(1);
            }
        }
        else if (strcmp(argv[i], "-default") == 0)
        {
            use_default = 1;
        }
        else if (strcmp(argv[i], "-debug") == 0)
        {
            debug = 1;
        }
    }
}

int find_free_port(int min_port, int max_port)
{
    if (min_port < 1024 || max_port > 65535 || min_port > max_port)
    {
        fprintf(stderr, "Invalid port range: %d-%d\n", min_port, max_port);
        return -1;
    }

    int sockfd;
    struct sockaddr_in serv_addr;

    for (int port = min_port; port <= max_port; port++)
    {
        // Create a TCP socket
        sockfd = socket(AF_INET, SOCK_STREAM, 0);
        if (sockfd < 0)
        {
            perror("Socket creation failed");
            continue; // Try the next port
        }

        // Configure server address structure
        memset(&serv_addr, 0, sizeof(serv_addr));
        serv_addr.sin_family = AF_INET;
        serv_addr.sin_addr.s_addr = INADDR_ANY;
        serv_addr.sin_port = htons(port);

        // Attempt to bind the socket to the current port
        if (bind(sockfd, (struct sockaddr *)&serv_addr, sizeof(serv_addr)) == 0)
        {
            // Successfully bound to the port
            close(sockfd);
            return port;
        }

        // Binding failed; close the socket and try the next port
        close(sockfd);
    }

    // No free port found in the specified range
    fprintf(stderr, "No free port found in the range %d-%d\n", min_port, max_port);
    return -1;
}

int insert_file(char *path)
{
    if (MAX_PATHS <= ss_stats.numberOfFiles)
    {
        fprintf(stderr, "Maximum number of files reached.\n");
        return -1;
    }

    struct file_ll_node *new_file = (struct file_ll_node *)malloc(sizeof(struct file_ll_node));
    if (new_file == NULL)
    {
        perror("malloc");
        return -1;
    }

    strcpy(new_file->path, path);
    new_file->next = NULL;

    return 0;
}

// int connect_to_server(char *ip, int port)
// {
//     // Create socket and store return value
//     socket_ss_initial = socket(AF_INET, SOCK_STREAM, 0);
//     if (socket_ss_initial == -1)
//     {
//         perror("socket");
//         return -1;
//     }

//     struct sockaddr_in ns_addr;
//     memset(&ns_addr, 0, sizeof(ns_addr));
//     ns_addr.sin_family = AF_INET;

//     // Convert IP string to network address
//     in_addr_t addr = inet_addr(ip);
//     if (addr == INADDR_NONE) {
//         perror("inet_addr");
//         close(socket_ss_initial);
//         return -1;
//     }
//     ns_addr.sin_addr.s_addr = addr;
//     ns_addr.sin_port = htons(port);

//     if (connect(socket_ss_initial, (struct sockaddr *)&ns_addr, sizeof(ns_addr)) == -1)
//     {
//         perror("connect");
//         close(socket_ss_initial);
//         return -1;
//     }

//     return 0; // Success
// }

int insert_dir(char *path)
{
    if (MAX_DIR <= ss_stats.numberOfDirectories)
    {
        fprintf(stderr, "Maximum number of directories reached.\n");
        return -1;
    }

    struct dir_ll_node *new_dir = (struct dir_ll_node *)malloc(sizeof(struct dir_ll_node));
    if (new_dir == NULL)
    {
        perror("malloc");
        return -1;
    }

    strcpy(new_dir->path, path);
    new_dir->next = NULL;

    return 0;
}

void scan_dir_recursive(const char *dir)
{
    if (debug)
        printf("Scanning directory: %s\n", dir);

    struct dirent *entry;
    DIR *dp;
    struct stat statbuf;
    char full_path[PATH_MAX];

    dp = opendir(dir);
    if (dp == NULL)
    {
        perror("opendir");
        return;
    }

    // Insert current directory
    if (insert_dir((char *)dir) == -1)
    {
        fprintf(stderr, "Failed to insert directory: %s\n", dir);
        return;
    }
    ss_stats.numberOfDirectories++;

    while ((entry = readdir(dp)) != NULL)
    {
        // Skip . and ..
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0)
            continue;

        // Build full path
        snprintf(full_path, PATH_MAX, "%s/%s", dir, entry->d_name);

        if (stat(full_path, &statbuf) == -1)
        {
            perror("stat");
            continue;
        }

        if (S_ISDIR(statbuf.st_mode))
        {
            // Directory - recursively scan
            scan_dir_recursive(full_path);
        }
        else if (S_ISREG(statbuf.st_mode))
        {
            // Regular file - add to list
            if (insert_file(full_path) == -1)
            {
                fprintf(stderr, "Failed to insert file: %s\n", full_path);
                continue;
            }
            ss_stats.numberOfFiles++;
            if (debug)
                printf("Added file: %s\n", full_path);
        }
    }

    closedir(dp);

    if (debug)
        printf("Finished scanning directory: %s\n", dir);
}

char *get_ip()
{
    char *ip = (char *)malloc(16);
    if (ip == NULL)
    {
        perror("malloc");
        return NULL;
    }

    char hostname[256];
    gethostname(hostname, sizeof(hostname));

    struct hostent *host_entry;
    host_entry = gethostbyname(hostname);

    strcpy(ip, inet_ntoa(*((struct in_addr *)host_entry->h_addr_list[0])));

    return ip;
}

int send_init_message()
{
    printf("Sending init message to naming server...\n");

    StorageServer *ss = (StorageServer *)malloc(sizeof(StorageServer));

    struct file_ll_node *temp = file_head;
    struct dir_ll_node *temp2 = dir_head;

    strcpy(ss->ip, get_ip());
    ss->c_port = ss_cl_port;
    ss->num_files = ss_stats.numberOfFiles;
    ss->num_dirs = ss_stats.numberOfDirectories;

    for (int i = 0; i < ss_stats.numberOfFiles; i++)
    {
        if (temp == NULL)
        {
            break;
        }
        strcpy(ss->files[i], temp->path);
        temp = temp->next;
    }

    for (int i = 0; i < ss_stats.numberOfDirectories; i++)
    {
        if (temp2 == NULL)
        {
            break;
        }
        strcpy(ss->dirs[i], temp2->path);
        temp2 = temp2->next;
    }
    // connect to naming server
    socket_ss_initial = socket(AF_INET, SOCK_STREAM, 0);
    if (socket_ss_initial == -1)
    {
        perror("socket");
        return -1;
    }

    struct sockaddr_in ns_addr;
    memset(&ns_addr, 0, sizeof(ns_addr));
    ns_addr.sin_family = AF_INET;
    ns_addr.sin_addr.s_addr = inet_addr(ns_ip);
    ns_addr.sin_port = htons(ns_port);

    if (connect(socket_ss_initial, (struct sockaddr *)&ns_addr, sizeof(ns_addr)) == -1)
    {
        perror("connect");
        close(socket_ss_initial);
        return -1;
    }

    // send struct to naming server
    if (send(socket_ss_initial, ss, sizeof(StorageServer), 0) == -1)
    {
        perror("send");
        return -1;
    }

    printf("Sent init message to naming server\n");
    printf("Waiting for response...\n");

    // REQUEST temp_response;
    // // get response struct from naming server
    // if (recv(socket_ss_initial, (void *)&temp_response, sizeof(REQUEST), 0) == -1)
    // {
    //     perror("recv");
    //     return -1;
    // }
    

    // ss_id = temp_response.FLAGS;
    printf("Received response from naming server: %d\n", ss_id);
    sleep(3);


    return 0;
}

int init_storage_server(char *storage_dir)
{
    if (debug)
        printf("Initializing storage server...\n");

    // Initialize stats
    ss_stats.numberOfFiles = 0;
    ss_stats.numberOfDirectories = 0;

    // scan all files and directories in the storage directory

    if (use_default)
    {
        printf("Using %s as storage directory\n", default_storage_dir);
        strcpy(storage_dir, default_storage_dir);
    }
    else if (strlen(storage_dir) == 0)
    {
        printf("Enter the storage directory: ");
        scanf("%s", storage_dir);
    }

    scan_dir_recursive(storage_dir);

    // get ip address of naming server
    if (use_default)
    {
        printf("Using %s as NS IP\n", default_ns_ip);
        strcpy(ns_ip, default_ns_ip);
    }
    else
    {
        printf("Enter the IP address of the naming server: ");
        scanf("%s", ns_ip);
    }

    // get port of naming server
    if (use_default)
    {
        printf("Using %d as NS port\n", default_ns_port);
        ns_port = default_ns_port;
    }
    else
    {
        printf("Enter the port of the naming server: ");
        scanf("%d", &ns_port);
    }

    // get port of storage server for name server and client connection
    if (auto_mode)
    {
        ss_ns_port = find_free_port(1024, 65535);
        ss_cl_port = find_free_port(ss_ns_port + 1, 65535);
        printf("Using port %d for naming server connection\n", ss_ns_port);
        printf("Using port %d for client connection\n", ss_cl_port);
    }
    else
    {
        printf("Enter the port for naming server connection: ");
        scanf("%d", &ss_ns_port);
        printf("Enter the port for client connection: ");
        scanf("%d", &ss_cl_port);
    }

    char ss_ip[16];
    strcpy(ss_ip, get_ip());

    printf("\n Choose which files to make accessible:\n");
    printf("1) All files\n");
    printf("2) Select files\n");
    printf("3) Select directories\n");
    printf("4) Specify paths\n");
    printf("5) None\n>> ");

    int choice;
    scanf("%d", &choice);

    if (choice == 2)
    {
        // Print all files and get input from user on which files to make accessible
        struct file_ll_node *temp = file_head;
        struct file_ll_node *prev = NULL;

        printf("Files on the storage server: (press 1 to make accessible or 0 to remove)\n");
        int f_count = 1;
        while (temp != NULL)
        {
            printf("%d) %s: ", f_count, temp->path);
            int user_choice;
            if (scanf("%d", &user_choice) != 1)
            {
                fprintf(stderr, "Invalid input. Exiting selection.\n");
                break;
            }

            if (user_choice == 0)
            {
                // Remove file from list of accessible files
                if (prev == NULL)
                {
                    // Removing the head node
                    file_head = temp->next;
                    temp = file_head;
                }
                else
                {
                    prev->next = temp->next;
                    temp = temp->next;
                }
                if (debug)
                    printf("File removed.\n");
            }
            else
            {
                // Move to the next node
                prev = temp;
                temp = temp->next;
            }
            f_count++;
            printf("\n");
        }
    }
    else if (choice == 3)
    {
        // Print all directories and get input from user on which directories to make accessible
        struct dir_ll_node *temp = dir_head;
        struct dir_ll_node *prev = NULL;

        printf("Directories on the storage server: (press 1 to make accessible or 0 to remove)\n");
        int d_count = 1;
        while (temp != NULL)
        {
            printf("%d) %s: ", d_count, temp->path);
            int user_choice;
            if (scanf("%d", &user_choice) != 1)
            {
                fprintf(stderr, "Invalid input. Exiting selection.\n");
                break;
            }

            if (user_choice == 0)
            {
                // Remove directory from list of accessible directories
                struct dir_ll_node *to_remove = temp;
                if (prev == NULL)
                {
                    // Removing the head node
                    dir_head = temp->next;
                    temp = dir_head;
                }
                else
                {
                    // Removing a non-head node
                    prev->next = temp->next;
                    temp = temp->next;
                }

                free(to_remove);
                ss_stats.numberOfDirectories--;
                if (debug)
                    printf("Directory removed.\n");
            }
            else
            {
                // Move to the next node
                prev = temp;
                temp = temp->next;
            }
            d_count++;
            printf("\n");
        }
    }
    else if (choice == 4)
    {
        // free all directories
        struct dir_ll_node *temp = dir_head;
        struct dir_ll_node *prev = NULL;
        while (temp != NULL)
        {
            struct dir_ll_node *next = temp->next;
            free(temp);
            temp = next;
        }
        dir_head = NULL;
        ss_stats.numberOfDirectories = 0;

        // free all files
        struct file_ll_node *temp_file = file_head;
        struct file_ll_node *prev_file = NULL;
        while (temp_file != NULL)
        {
            struct file_ll_node *next = temp_file->next;
            free(temp_file);
            temp_file = next;
        }
        file_head = NULL;
        ss_stats.numberOfFiles = 0;

        // get paths from user and make them accessible
        printf("Enter paths. Enter 'done' when finished.\n");
        while (true)
        {
            char path[PATH_MAX];
            scanf("%s", path);
            if (strcmp(path, "done") == 0)
                break;
            // check if path is valid
            struct stat path_stat;
            if (stat(path, &path_stat) == -1)
            {
                perror("stat");
                continue;
            }
            // check if file or directory
            if (S_ISREG(path_stat.st_mode))
            {
                insert_file(path);
                ss_stats.numberOfFiles++;
            }
            else if (S_ISDIR(path_stat.st_mode))
            {
                insert_dir(path);
                ss_stats.numberOfDirectories++;
            }
        }
    }

    // print the file and directories along with the number of files and directories
    if (debug)
    {
        struct file_ll_node *f = file_head;
        struct dir_ll_node *d = dir_head;
        printf("Files:\n");
        while (f != NULL)
        {
            printf("%s\n", f->path);
            f = f->next;
        }
        printf("Directories:\n");
        while (d != NULL)
        {
            printf("%s\n", d->path);
            d = d->next;
        }
        printf("Number of Files: %d\n", ss_stats.numberOfFiles);
        printf("Number of Directories: %d\n", ss_stats.numberOfDirectories);
    }

    // printf("Attempting to connect to the Naming Server at %s:%d\n", ns_ip, ns_port);
    // // Establish TCP connection to the Naming Server
    // socket_ss_initial = connect_to_server(ns_ip, ns_port);

    // if (socket_ss_initial == -1)
    // {
    //     fprintf(stderr, "Failed to connect to the Naming Server at %s:%d\n", ns_ip, ns_port);
    //     exit(EXIT_FAILURE);
    // }

    // printf("Connected to Naming Server at %s:%d\n", ns_ip, ns_port);

    // Connect to the Naming Server
    if (send_init_message() != 0)
    {
        fprintf(stderr, "Failed to send init message.\n");
        close(socket_ss_initial);
        exit(EXIT_FAILURE);
    }

    // print success message
    printf("Storage server initialized successfully\n");

    if (debug)
    {
        printf("Storage server IP: %s\n", ss_ip);
        printf("Naming server port: %d\n", ss_ns_port);
        printf("Client port: %d\n", ss_cl_port);
        printf("Storage server ID: %d\n", ss_id);
        printf("Storage server directory: %s\n", storage_dir);
        printf("--------------------------------------------------");
    }

    return 0;
}

void handle_termination(int signum)
{
    printf("Terminating storage server...\n");
    // cleanup

    // free all allocated memory
    // close all open sockets
    // close inital socket
    close(socket_server_cc);
    // close all threads

    printf("Storage server terminated\n");
    printf("Bye (⁠╥⁠﹏⁠╥⁠)!!\n");
    printf("© 2024 VA");
    exit(EXIT_SUCCESS);
}

void *nm_request_handler(void *arg)
{
    // create socket for naming server connection
    // socket_ss_nm = connect_to_server(ns_ip, ns_port);
    if (socket_ss_nm == -1)
    {
        fprintf(stderr, "Failed to connect to the Naming Server at %s:%d\n", ns_ip, ns_port);
        exit(EXIT_FAILURE);
    }
    char command[MAX_BUFFER];
    while (1)
    {
        // receive request from naming server
        if (recv(socket_ss_nm, command, MAX_BUFFER, 0) == -1)
        {
            perror("recv");
            continue;
        }
    }

    return NULL;
}

void *client_request_handler(void *arg)
{

    return NULL;
}

void *watchdog_function(void *arg)
{
    // create socket for watchdog connection
    socket_ss_watchdog = socket(AF_INET, SOCK_STREAM, 0);
    if (socket_ss_watchdog == -1)
    {
        perror("socket");
        exit(EXIT_FAILURE);
    }

    // connect to naming server
    struct sockaddr_in ns_addr;
    memset(&ns_addr, 0, sizeof(ns_addr));
    ns_addr.sin_family = AF_INET;
    ns_addr.sin_addr.s_addr = inet_addr(ns_ip);
    ns_addr.sin_port = htons(ns_port);

    if (connect(socket_ss_watchdog, (struct sockaddr *)&ns_addr, sizeof(ns_addr)) == -1)
    {
        perror("connect");
        close(socket_ss_watchdog);
        exit(EXIT_FAILURE);
    }

    struct file_ll_node *temp = file_head;
    struct dir_ll_node *temp2 = dir_head;

    while (1)
    {
        // send storage struct to the naming server every 5 seconds
        StorageServer *ss = (StorageServer *)malloc(sizeof(StorageServer));
        strcpy(ss->ip, get_ip());
        ss->c_port = ss_cl_port;
        ss->num_files = ss_stats.numberOfFiles;
        ss->num_dirs = ss_stats.numberOfDirectories;

        for (int i = 0; i < ss_stats.numberOfFiles; i++)
        {
            if (temp == NULL)
            {
                break;
            }
            strcpy(ss->files[i], temp->path);
            temp = temp->next;
        }

        for (int i = 0; i < ss_stats.numberOfDirectories; i++)
        {
            if (temp2 == NULL)
            {
                break;
            }
            strcpy(ss->dirs[i], temp2->path);
            temp2 = temp2->next;
        }

        // send struct to naming server
        if (send(socket_ss_watchdog, ss, sizeof(StorageServer), 0) == -1)
        {
            perror("send");
            printf("Naming server connection lost\n");
            close(socket_ss_watchdog);
            handle_termination(0);
        }

        sleep(TIME_BETWEEN_PINGS);
    }
}

int main(int argc, char *argv[])
{
    // handle termination signals
    signal(SIGINT, handle_termination);
    signal(SIGTSTP, handle_termination);

    // parse command line arguments and set global variables
    parse_args(argc, argv);

    // initalize storage server
    if (init_storage_server(storage_dir))
    {
        fprintf(stderr, "Failed to initialize storage server\n");
        exit(EXIT_FAILURE);
    }

    // create threads for watchdog, naming server connection and client connection
    pthread_t watchdog_thread, ns_connection, client_connection;
    // if (pthread_create(&watchdog_thread, NULL, watchdog_function, NULL))
    // {
    //     perror("Failed to create heartbeat thread");
    //     exit(1);
    // }
    if (pthread_create(&ns_connection, NULL, nm_request_handler, NULL) != 0)
    {
        perror("Failed to create naming server connection thread");
        exit(1);
    }
    if (pthread_create(&client_connection, NULL, client_request_handler, NULL))
    {
        perror("Failed to create client connection thread");
        exit(1);
    }

    // pthread_join(watchdog_thread, NULL);
    pthread_join(ns_connection, NULL);
    pthread_join(client_connection, NULL);
    return 0;
}

// requirements
/* 1. Naming server -> Delete file
                    -> Read file
                    -> Write file
                    -> Init SS
    2. Client Server -> Read file
                    -> Write file
                    -> file info


2 sockets in SS -> 1 for client
            -> 1 for naming server

if needed 1 watchdog socket which will connect to naming server and check if it is alive or not (And let the naming server know if it is not alive)

*/

// Delete file
void delete_file(char *filename, int socket)
{
    // send delete request to naming server
    // receive response from naming server
    // return response
}

// Read file
void read_file(char *filename, int socket)
{
    // send read data on socket
}

// Write file
void write_file(char *filename, int socket)
{
    // receive write data from socket
}

// file info
void file_info(char *filename, int socket)
{
    // send file info struct
}
