    // SS server
    // VA 2024
     
    #include "../common/headers.h"
    #include "../common/colors.h"
    #include "ss.h"
     
    // Global variables
    char storage_dir[PATH_MAX];
    struct file_ll_node *file_head = NULL;
    struct dir_ll_node *dir_head = NULL;
    struct stats ss_stats;
     
    // Flags
    int debug = 0;
    int auto_mode = 0;
    int use_default = 0;
     
    // Self ports (SS)
    int ss_ns_port; // port for naming server connection
    int ss_cl_port; // port for client connection
    int ss_wt_port; // port for watchdog thread
     
    // ip and sockets
    int ss_id;      // unique id assigned by naming server
    char ns_ip[16]; // ip of naming server
    int ns_port;    // port of naming server
    int ns_watch_port;
     
    // Sockets for SS
    int socket_ss_nm;       // NamingServerConnection Thread
    int socket_ss_watchdog; // Watchdog Thread
    int socket_ss_cc;       // ClientConnection Thread
     
    // threads
    pthread_t watchdog_thread;
    pthread_t ns_connection;
    pthread_t client_connection;
     
    // #ifdef _WIN32
    // #include <windows.h>
    // #endif
     
    // void play_beep()
    // {
    // #ifdef _WIN32
    //     // Beep(frequency, duration) - Windows
    //     Beep(750, 300); // 750 Hz for 300 milliseconds
    // #elif __APPLE__
    //     // Play a system sound on macOS
    //     system("afplay /System/Library/Sounds/Glass.aiff &");
    // #elif __linux__
    //     // Attempt to play a sound using paplay (PulseAudio) or aplay (ALSA) on Linux
    //     if (system("paplay /usr/share/sounds/freedesktop/stereo/complete.oga &") != 0)
    //     {
    //         // Fallback to alert character if paplay fails
    //         printf("\a");
    //         fflush(stdout);
    //     }
    // #else
    //     // Fallback to alert character for other platforms
    //     printf("\a");
    //     fflush(stdout);
    // #endif
    // }
     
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
                use_default = 0;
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
     
    void handle_termination(int signum)
    {
        printf("\nTerminating storage server...\n");
        // // terminate all threads
        // // Cancel threads
        pthread_cancel(watchdog_thread);
        pthread_cancel(ns_connection);
        pthread_cancel(client_connection);
     
        // Join threads to ensure they have terminated
        pthread_join(watchdog_thread, NULL);
        pthread_join(ns_connection, NULL);
        pthread_join(client_connection, NULL);
     
        // free all allocated memory
        // struct file_ll_node *temp_file = file_head;
        // while (temp_file != NULL)
        // {
        //     struct file_ll_node *next = temp_file->next;
        //     free(temp_file);
        //     temp_file = next;
        // }
        // file_head = NULL;
     
        // struct dir_ll_node *temp_dir = dir_head;
        // while (temp_dir != NULL)
        // {
        //     struct dir_ll_node *next = temp_dir->next;
        //     free(temp_dir);
        //     temp_dir = next;
        // }
     
        // close all open sockets
        close(socket_ss_nm);
        close(socket_ss_watchdog);
        close(socket_ss_cc);
     
        printf("Storage server terminated\n");
        printf("Bye (⁠╥⁠﹏⁠╥⁠)!!\n");
        printf("© 2024 VA\n");
        exit(EXIT_SUCCESS);
    }
     
    // Custom function to get filename from path
    char *get_filename(const char *path)
    {
        const char *last_slash = strrchr(path, '/');
        if (last_slash != NULL)
        {
            return (char *)(last_slash + 1);
        }
        return (char *)path;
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
     
        strcpy(new_file->path, path + strlen(storage_dir));
        new_file->next = NULL;
     
        // strcpy(new_file->path, path);
        if (file_head == NULL)
        {
            file_head = new_file;
        }
        else
        {
            struct file_ll_node *temp = file_head;
            while (temp->next != NULL)
            {
                temp = temp->next;
            }
            temp->next = new_file;
        }
     
        return 0;
    }
     
    int insert_dir(const char *path)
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
     
        // relative path from storage directory
        strcpy(new_dir->path, path + strlen(storage_dir));
        new_dir->next = NULL;
        if (strlen(new_dir->path) == 0)
        {
            strcpy(new_dir->path, "/");
        }
     
        if (dir_head == NULL)
        {
            dir_head = new_dir;
        }
        else
        {
            struct dir_ll_node *temp = dir_head;
            while (temp->next != NULL)
            {
                temp = temp->next;
            }
            temp->next = new_dir;
        }
     
        return 0;
    }
     
    int scan_dir_recursive(const char *dir)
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
            return -1;
        }
     
        // Insert current directory
        if (insert_dir(dir) == -1)
        {
            fprintf(stderr, "Failed to insert directory: %s\n", dir);
            return -1;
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
     
        return 0;
    }
     
    char *get_ip()
    {
        char *ip = malloc(INET_ADDRSTRLEN);
        if (ip == NULL)
        {
            perror("malloc");
            return NULL;
        }
     
        struct ifaddrs *ifaddr, *ifa;
        int success = getifaddrs(&ifaddr);
        if (success == -1)
        {
            perror("getifaddrs");
            free(ip);
            return NULL;
        }
     
        // Iterate over the linked list of interfaces
        for (ifa = ifaddr; ifa != NULL; ifa = ifa->ifa_next)
        {
            // Skip interfaces without an address
            if (ifa->ifa_addr == NULL)
                continue;
     
            // Check for IPv4 addresses
            if (ifa->ifa_addr->sa_family == AF_INET)
            {
                struct sockaddr_in *in_addr = (struct sockaddr_in *)ifa->ifa_addr;
     
                // Convert the address to a readable string
                const char *result = inet_ntop(AF_INET, &in_addr->sin_addr, ip, INET_ADDRSTRLEN);
                if (result == NULL)
                {
                    perror("inet_ntop");
                    continue;
                }
     
                // Skip the loopback address
                if (strcmp(ip, "127.0.0.1") != 0)
                {
                    break; // Found a valid non-loopback IP
                }
            }
        }
     
        freeifaddrs(ifaddr); // Free the linked list
     
        // Check if a valid IP was found
        if (strcmp(ip, "127.0.0.1") == 0)
        {
            fprintf(stderr, "No non-loopback IPv4 address found.\n");
            free(ip);
            return NULL;
        }
     
        return ip;
    }
     
    int send_init_message()
    {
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
     
        // print values in struct
        if (debug)
        {
            printf("IP: %s\n", ss->ip);
            printf("Client Port: %d\n", ss->c_port);
            printf("Number of Files: %d\n", ss->num_files);
            printf("Number of Directories: %d\n", ss->num_dirs);
            printf("Files:\n");
            for (int i = 0; i < ss->num_files; i++)
            {
                printf("%s\n", ss->files[i]);
            }
            printf("Directories:\n");
            for (int i = 0; i < ss->num_dirs; i++)
            {
                printf("%s\n", ss->dirs[i]);
            }
        }
     
        // connect to naming server
        socket_ss_nm = socket(AF_INET, SOCK_STREAM, 0);
        if (socket_ss_nm == -1)
        {
            perror("socket");
            return -1;
        }
     
        struct sockaddr_in ns_addr;
        memset(&ns_addr, 0, sizeof(ns_addr));
        ns_addr.sin_family = AF_INET;
        ns_addr.sin_addr.s_addr = inet_addr(ns_ip);
        ns_addr.sin_port = htons(ns_port);
     
        if (connect(socket_ss_nm, (struct sockaddr *)&ns_addr, sizeof(ns_addr)) == -1)
        {
            perror("connect");
            close(socket_ss_nm);
            return -1;
        }
     
        if (debug)
            printf("Connected to naming server\n");
        // send struct to naming server
        if (send(socket_ss_nm, ss, sizeof(StorageServer), 0) == -1)
        {
            printf("Naming server disconnect\n");
            handle_termination(0);
        }
     
        if (debug)
            printf("Init message sent\n");
     
        REQUEST temp_response;
        // // get response struct from naming server
        if (RECV(socket_ss_nm, (void *)&temp_response, sizeof(REQUEST), 0) == -1)
        {
            // perror("RECV");
            printf("Naming server disconnect\n");
            handle_termination(0);
            return -1;
        }
     
        ns_watch_port = temp_response.FLAGS;
        if (debug)
            printf("Received response from naming server: %d\n", ns_watch_port);
     
        return 0;
    }
     
    int init_storage_server(char *storage_dir)
    {
        // clear the terminal
        printf("\033[H\033[J");
     
        // print the banner
        // printf(DARK_BLUE WHTB"███╗   ██╗ █████╗ ███╗   ███╗██╗███╗   ██╗ ██████╗       ███████╗███████╗██████╗ ██╗   ██╗███████╗██████╗\n");
        // printf("████╗  ██║██╔══██╗████╗ ████║██║████╗  ██║██╔════╝       ██╔════╝██╔════╝██╔══██╗██║   ██║██╔════╝██╔══██╗\n");
        // printf(" ██║███████║██╔████╔██║██║██╔██╗ ██║██║  ███╗    ███████  ╗█████╗  ██████╔╝██║   ██║█████╗  ██████╔╝      \n");
        // printf("██║╚██╗██║██╔══██║██║╚██╔╝██║██║██║╚██╗██║██║   ██║      ╚════██║██╔══╝  ██╔══██╗╚██╗ ██╔╝██╔══╝  ██╔══██╗\n");
        // printf("██║ ╚████║██║  ██║██║ ╚═╝ ██║██║██║ ╚████║╚██████╔╝      ███████║███████╗██║  ██║ ╚████╔╝ ███████╗██║  ██║\n");
        // printf("╚═╝  ╚═══╝╚═╝  ╚═╝╚═╝     ╚═╝╚═╝╚═╝  ╚═══╝ ╚═════╝       ╚══════╝╚══════╝╚═╝  ╚═╝  ╚═══╝  ╚══════╝╚═╝  ╚═╝\n");
        // printf("\n\n"reset);
     
        printf(DARK_BLUE WHTB "┏━━━┓━┏┓━━━━━━━━━━━━━━━━━━━━━━━━━┏━━━┓━━━━━━━━━━━━━━━━━━\n");
        printf("┃┏━┓┃┏┛┗┓━━━━━━━━━━━━━━━━━━━━━━━━┃┏━┓┃━━━━━━━━━━━━━━━━━━\n");
        printf("┃┗━━┓┗┓┏┛┏━━┓┏━┓┏━━┓━┏━━┓┏━━┓━━━━┃┗━━┓┏━━┓┏━┓┏┓┏┓┏━━┓┏━┓\n");
        printf("┗━━┓┃━┃┃━┃┏┓┃┃┏┛┗━┓┃━┃┏┓┃┃┏┓┃━━━━┗━━┓┃┃┏┓┃┃┏┛┃┗┛┃┃┏┓┃┃┏┛\n");
        printf("┃┗━┛┃━┃┗┓┃┗┛┃┃┃━┃┗┛┗┓┃┗┛┃┃┃━┫━━━━┃┗━┛┃┃┃━┫┃┃━┗┓┏┛┃┃━┫┃┃━\n");
        printf("┗━━━┛━┗━┛┗━━┛┗┛━┗━━━┛┗━┓┃┗━━┛━━━━┗━━━┛┗━━┛┗┛━━┗┛━┗━━┛┗┛━\n");
        printf("━━━━━━━━━━━━━━━━━━━━━┏━┛┃━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━\n");
        printf("━━━━━━━━━━━━━━━━━━━━━┗━━┛━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━\n" reset);
     
        if (debug)
            printf("Initializing storage server...\n");
     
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
     
        // Initialize stats
        ss_stats.numberOfFiles = 0;
        ss_stats.numberOfDirectories = 0;
     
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
        // if (use_default)
        // {
        //     printf("Using %d as NS port\n", default_ns_port);
        //     ns_port = default_ns_port;
        // }
        // else
        // {
        printf("Enter the port of the naming server: ");
        scanf("%d", &ns_port);
        // }
     
        // get port of storage server for name server and client connection
        if (auto_mode)
        {
            ss_ns_port = find_free_port(1024, 65535);
            ss_cl_port = find_free_port(ss_ns_port + 1, 65535);
            ss_wt_port = find_free_port(ss_cl_port + 1, 65535);
            if (debug)
            {
                printf("Using port %d for naming server connection\n", ss_ns_port);
                printf("Using port %d for client connection\n", ss_cl_port);
                printf("Using port %d for watchdog thread\n", ss_wt_port);
            }
        }
        else
        {
            printf("Enter the port for naming server connection: ");
            scanf("%d", &ss_ns_port);
            printf("Enter the port for client connection: ");
            scanf("%d", &ss_cl_port);
            printf("Enter the port for watchdog thread: ");
            scanf("%d", &ss_wt_port);
        }
     
        char ss_ip[16];
        strcpy(ss_ip, get_ip());
        int choice;
     
        if (!use_default)
        {
            printf("\n Choose which files to make accessible:\n");
            printf("1) All files\n");
            printf("2) Select files\n");
            printf("3) Select directories\n");
            printf("4) Specify paths\n");
            printf("5) None\n>> ");
     
            scanf("%d", &choice);
        }
        else
        {
            choice = 1;
        }
     
        if (choice==1 || choice==2 || choice==3)
        {
            // convert to real path
            char converted[PATH_MAX];
            realpath(storage_dir, converted);
            // strcpy(storage_dir, converted);
     
            scan_dir_recursive(storage_dir);
     
            if (debug)
                printf("Finished scanning storage directory\n");
        }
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
            // struct dir_ll_node *temp = dir_head;
            // while (temp != NULL)
            // {
            //     struct dir_ll_node *next = temp->next;
            //     free(temp);
            //     temp = next;
            // }
            // dir_head = NULL;
            // ss_stats.numberOfDirectories = 0;
     
            // // free all files
            // struct file_ll_node *temp_file = file_head;
     
            // while (temp_file != NULL)
            // {
            //     struct file_ll_node *next = temp_file->next;
            //     free(temp_file);
            //     temp_file = next;
            // }
            // file_head = NULL;
            // ss_stats.numberOfFiles = 0;
            printf("Relative mode: All paths are relative to the storage directory\n");
            int rel = 1;
            // get paths from user and make them accessible
            printf("Enter paths. Enter 'done' when finished.\n");
            char temp_path[PATH_MAX];
            while (true)
            {
                char path[PATH_MAX];
                scanf("%s", path);
                if (strcmp(path, "done") == 0)
                    break;
     
                strcpy(temp_path, storage_dir); 
                // strcat(temp_path, "/");
                strcat(temp_path, path);
     
                strcpy(path, temp_path);
     
                // check if path is valid
                if (debug)
                    printf("Checking path: %s\n", path);
     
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
     
        // Connect to the Naming Server
        if (send_init_message() != 0)
        {
            fprintf(stderr, "Failed to send init message.\n");
            close(socket_ss_nm);
            exit(EXIT_FAILURE);
        }
     
        // print success message
        printf(HBLU "Storage server initialized successfully\n" reset);
     
        printf(LIGHT_BLUE_COLOR "--------------------------------------------------\n");
        printf("Storage server IP: %s\n", ss_ip);
        printf("Naming server port: %d\n", ss_ns_port);
        printf("Client port: %d\n", ss_cl_port);
        printf("Watchdog thread port: %d\n", ss_wt_port);
        printf("Storage server ID: %d\n", ss_id);
        printf("Storage server directory: %s\n", storage_dir);
        printf("--------------------------------------------------\n" reset);
     
        return 0;
    }
     
    static void _mkdir(const char *dir)
    {
        char tmp[256];
        char *p = NULL;
        size_t len;
     
        snprintf(tmp, sizeof(tmp), "%s", dir);
        len = strlen(tmp);
        if (tmp[len - 1] == '/')
            tmp[len - 1] = 0;
        for (p = tmp + 1; *p; p++)
            if (*p == '/')
            {
                *p = 0;
                mkdir(tmp, S_IRWXU);
                *p = '/';
            }
        mkdir(tmp, S_IRWXU);
    }
     
    void create_file(char *filepath, int socket)
    {
        // create true path from relative path
        char true_path[PATH_MAX];
        strcpy(true_path, storage_dir);
        // strcat(true_path, "/");
        strcat(true_path, filepath);
     
        if (debug)
            printf("Creating file: %s\n", true_path);
     
        // create intermediate directories if they don't exist
        // split into directories and file name based on the last '/'
        char dir[PATH_MAX];
        // char file[PATH_MAX];
        char *last_slash = strrchr(true_path, '/');
        RESPONSE response = {0};
        if (last_slash == NULL)
        {
            fprintf(stderr, "Invalid file path: %s\n", true_path);
            response.Error_Code = OP404;
        }
        else
        {
            strncpy(dir, true_path, last_slash - true_path);
            dir[last_slash - true_path] = '\0';
            // strcpy(file, last_slash + 1);
     
            _mkdir(dir);
     
            // open file
            FILE *file = fopen(true_path, "a");
            if (file == NULL)
            {
                perror("File open failed");
                response.Error_Code = OP404;
            }
            else
            {
                response.Error_Code = OPDONE;
                fclose(file);
            }
     
            response.FLAGS = 0;
            response.CMD = 1;
            // strcpy(response->Storage_IP, get_ip());
            response.Storage_Port = ss_cl_port;
     
            // strcpy(response.Response_Data, "");
            response.done = 1;
     
            // send struct
            if (send(socket, &response, sizeof(RESPONSE), 0) == -1)
            {
                perror(BHRED "send" reset);
                printf(BHRED "SEND ACK for create file failed" reset);
                return;
            }
        }
     
        return;
    }
     
    void create_dir(char *filepath, int socket)
    {
     
        printf("%s\n", filepath);
        // create true path from relative path
        char true_path[PATH_MAX];
        char converted[PATH_MAX];
        strcpy(true_path, storage_dir);
        // strcat(true_path, "/");
        strcat(true_path, filepath);
     
        if (debug)
            printf("Creating dir: %s\n", true_path);
     
        // create intermediate directories if they don't exist
        // split into directories and file name based on the last '/'
        char dir[PATH_MAX];
     
        char *last_slash = strrchr(true_path, '/');
        RESPONSE response = {0};
        if (last_slash == NULL)
        {
            fprintf(stderr, "Invalid file path: %s\n", true_path);
            response.Error_Code = OP404;
        }
        else
        {
     
            _mkdir(true_path);
     
            response.FLAGS = 0;
            response.CMD = 1;
            response.Storage_Port = ss_cl_port;
            response.Error_Code = OPDONE;
            response.done = 1;
        }
        // send struct
        if (send(socket, &response, sizeof(RESPONSE), 0) == -1)
        {
            perror("send");
            printf("SEND ACK for create dir failed");
            return;
        }
        return;
    }
     
    void delete_file(char *filepath, int socket)
    {
        int error_code = OPDONE;
        // create true path from relative path
        char true_path[PATH_MAX];
        char converted[PATH_MAX];
        strcpy(true_path, storage_dir);
        // strcat(true_path, "/");
        strcat(true_path, filepath);
        realpath(true_path, converted);
     
        if (debug)
            printf("Deleting file: %s\n", converted);
     
        RESPONSE response = {0};
     
        // delete file
        if (remove(converted) == -1)
        {
            perror("remove");
            error_code = OP404;
            response.Error_Code = error_code;
            // check if file exits if it does send OP500
            if (access(converted, F_OK) != -1)
            {
                error_code = OP500;
            }
            response.done = 0;
        }
        else
        {
            response.Error_Code = error_code;
            response.done = 1;
        }
     
        response.FLAGS = 0;
        response.CMD = 1;
     
        // send struct
        if (send(socket, &response, sizeof(RESPONSE), 0) == -1)
        {
            perror("send");
            return;
        }
     
        return;
    }
     
    int delete_dir_recursive(const char *path)
    {
        DIR *dir = opendir(path);
        if (dir == NULL)
        {
            perror("opendir");
            return -1;
        }
     
        struct dirent *entry;
        int ret = 0;
     
        while ((entry = readdir(dir)) != NULL)
        {
            if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0)
                continue;
     
            char full_path[PATH_MAX];
            snprintf(full_path, sizeof(full_path), "%s/%s", path, entry->d_name);
     
            struct stat statbuf;
            if (stat(full_path, &statbuf) == -1)
            {
                perror("stat");
                ret = -1;
                continue;
            }
     
            if (S_ISDIR(statbuf.st_mode))
            {
                if (delete_dir_recursive(full_path) == -1)
                {
                    ret = -1;
                }
            }
            else
            {
                if (remove(full_path) == -1)
                {
                    perror("remove");
                    ret = -1;
                }
            }
        }
     
        closedir(dir);
     
        if (rmdir(path) == -1)
        {
            perror("rmdir");
            ret = -1;
        }
     
        return ret;
    }
     
    // Update the delete_dir function to use delete_dir_recursive
    void delete_dir(char *filepath, int socket)
    {
     
        int error_code = OPDONE;
        // create true path from relative path
        char true_path[PATH_MAX];
        char converted[PATH_MAX];
        strcpy(true_path, storage_dir);
        strcat(true_path, filepath);
        realpath(true_path, converted);
     
        if (debug)
            printf("Deleting dir: %s\n", converted);
     
        RESPONSE response = {0};
     
        // Delete directory recursively
        if (delete_dir_recursive(converted) == -1)
        {
            error_code = OP500;
        }
        else
        {
            error_code = OPDONE;
        }
     
        response.FLAGS = 0;
        response.CMD = 1;
        response.Storage_Port = ss_cl_port;
        strcpy(response.Response_Data, "");
     
        // send struct
        if (send(socket, &response, sizeof(RESPONSE), 0) == -1)
        {
            perror("send");
            return;
        }
    }
     
    // Read file
    void read_file(char *filepath, int socket)
    {
        int error_code = OPDONE;
        // create true path from relative path
        char true_path[PATH_MAX];
        char converted[PATH_MAX];
        strcpy(true_path, storage_dir);
        // strcat(true_path, "/");
        strcat(true_path, filepath);
        realpath(true_path, converted);
        if (debug)
            printf("Reading file: %s\n", converted);
     
        // open file
        FILE *file = fopen(converted, "r");
        if (file == NULL)
        {
            perror("File open failed");
            error_code = OP404;
     
            // create error struct
            RESPONSE response = {0};
            response.FLAGS = 0;
            response.CMD= 1;
            strcpy(response.Storage_IP, get_ip());
            response.Storage_Port = ss_cl_port;
            response.Error_Code = error_code;
            strcpy(response.Response_Data, "");
            response.done = 1;
     
            // send struct
            if (send(socket, &response, sizeof(RESPONSE), 0) == -1)
            {
                perror("send");
                return;
            }
     
            return;
        }
     
        char buffer[MAX_BUFFER];
        int count = 1;
        // send data on socket to client / naming server with a buffer based method (using the response struct)
        while (fgets(buffer, MAX_BUFFER, file) != NULL)
        {
            RESPONSE resp = {0};
            resp.FLAGS = 0;
            resp.CMD = 1;
     
            resp.Error_Code = error_code;
            strcpy(resp.Response_Data, buffer);
            if (debug)
                printf("Sending: %s\n", resp.Response_Data);
     
            resp.done = 0;
     
            strcpy(resp.Response_Data, buffer);
     
            // send struct
            if (send(socket, &resp, sizeof(RESPONSE), 0) == -1)
            {
                perror("send");
                printf("SEND for read file failed");
                return;
            }
     
            if (resp.Error_Code != 0)
                break;
        }
     
        RESPONSE resp = {0};
        resp.FLAGS = 0;
        resp.CMD = 1;
        resp.Error_Code = error_code;
     
        if (debug)
            printf("Sending: done\n");
     
        resp.done = 1;
     
        strcpy(resp.Response_Data, "");
     
        // send struct
        if (send(socket, &resp, sizeof(RESPONSE), 0) == -1)
        {
            perror("send");
            printf("SEND ACK for read file failed");
            return;
        }
     
        fclose(file);
     
        printf("File read successfully\n");
     
        return;
    }
     
    // Write file
    void write_file(char *filepath, int socket)
    {
        int error_code = OPDONE;
     
        // create true path from relative path
        char true_path[PATH_MAX];
        char converted[PATH_MAX];
        strcpy(true_path, storage_dir);
        // strcat(true_path, "/");
        strcat(true_path, filepath);
        realpath(true_path, converted);
     
        if (debug)
            printf("Writing file: %s\n", converted);
     
        // open file
        FILE *file = fopen(converted, "w");
     
        if (file == NULL)
        {
            perror("File open failed");
            error_code = OP404;
     
            // create error struct
            RESPONSE response = {0};
            response.FLAGS = 0;
            response.CMD = 1;
            strcpy(response.Storage_IP, get_ip());
            response.Storage_Port = ss_cl_port;
            response.Error_Code = error_code;
            strcpy(response.Response_Data, "");
            response.done = 1;
     
            // send struct
            if (send(socket, &response, sizeof(RESPONSE), 0) == -1)
            {
                perror("send");
                printf("SEND error for write file failed");
                return;
            }
        }
     
        REQUEST request = {0};
        // receive data from client / naming server in a buffer based method (using the request struct)
        // is it possible to re request a chunk of data if it is not written properly
        // Answer -> Yes, we can re-request the data if it is not written properly
        // implemented by sending a response struct with error code OP500
        while (true)
        {
            if (recv(socket, &request, sizeof(REQUEST), MSG_WAITALL) == -1)
            {
                perror("RECV");
                printf("RECV error for write file failed");
                return;
            }
     
            // printf("Received: %s\n", request->Request_Data);
            char temp_buffer[MAX_BUFFER];
            strcpy(temp_buffer, request.Request_Data);
            if (debug)
                if (strlen(temp_buffer) > 0)
                    printf("Received: %s\n", temp_buffer);
            // write data to file
            if (fprintf(file, "%s", temp_buffer) < 0)
            {
                perror("fprintf");
                error_code = OP500;
                break;
            }
            if (fflush(file) != 0)
            {
                perror("fflush");
                error_code = OP500;
                break;
            }
     
            if (request.done == 1)
            {
                break;
            }
        }
     
        fclose(file);
     
     
        RESPONSE response = {0};
        response.FLAGS = 0;
        response.CMD = 1;
     
        response.Error_Code = error_code;
     
        response.done = error_code == OPDONE ? 1 : 0;
     
        // send struct
        if (send(socket, &response, sizeof(RESPONSE), 0) == -1)
        {
            perror("send");
            printf("SEND ACK for write file failed");
            return;
        }
     
        if (debug)
            printf("File written successfully\n");

        return;
    }
     
    void flush_buffer_to_file(FILE *file, WriteBuffer *buffer)
    {
        if (buffer->length > 0)
        {
            fwrite(buffer->data, 1, buffer->length, file);
            buffer->length = 0;
        }
    }
     
    void async_write_file(char *filepath, int socket, char *IP, int port)
    {
     
        // instead of writing to the file directly write to a large buffer and flush periodically
        int error_code = OPDONE;
     
        printf("Path: %s", filepath);
        // create true path from relative path
        char true_path[PATH_MAX];
        char converted[PATH_MAX];
        strcpy(true_path, storage_dir);
        // strcat(true_path, "/");
        strcat(true_path, filepath);
        realpath(true_path, converted);
     
        if (debug)
            printf("Asynchronously writing file: %s\n", converted);
     
        FILE *file = fopen(converted, "w");
        if (file != NULL)
        {
            fclose(file);
        }
     
        file = fopen(converted, "a");
        if (file == NULL)
        {
            perror("File open failed");
            return;
        }
     
        WriteBuffer buffer = {0};
        REQUEST request;
     
        while (1)
        {
            if (RECV(socket_ss_watchdog, &request, sizeof(REQUEST), 0) == -1)
            {
                perror("RECV");
                error_code = OP500;
                break;
            }
     
            size_t data_length = strlen(request.Request_Data);
            if (buffer.length + data_length > WRT_BUFFER_SIZE)
            {
                flush_buffer_to_file(file, &buffer);
            }
     
            memcpy(buffer.data + buffer.length, request.Request_Data, data_length);
            buffer.length += data_length;
     
            if (request.done == 1)
            {
                break;
            }
        }
     
        flush_buffer_to_file(file, &buffer);
        fclose(file);
     
        if (debug)
            printf("Asynchronous file write completed: %s\n", converted);
     
        CLIENT_ACK ack = {0};
        ack.done = ASYNC_SPECIFIER;
        ack.Error_Code = error_code;
        strcpy(ack.IP, IP);
        ack.port = port;
     
        if (send(socket, &ack, sizeof(CLIENT_ACK), 0) == -1)
        {
            perror("send");
            return;
        }
     
        return;
    }
     
    void append_file(char *filepath, int socket)
    {
        int error_code = OPDONE;
     
        // create true path from relative path
        char true_path[PATH_MAX];
        char converted[PATH_MAX];
        strcpy(true_path, storage_dir);
        // strcat(true_path, "/");
        strcat(true_path, filepath);
        realpath(true_path, converted);
     
        if (debug)
            printf("Writing file: %s\n", converted);
     
        // open file
        FILE *file = fopen(converted, "a");
        if (file == NULL)
        {
            perror("File open failed");
            error_code = OP404;
     
            // create error struct
            RESPONSE response = {0};
            response.FLAGS = 0;
            response.CMD = 1;
     
            // response->Storage_Port = ss_cl_port;
            response.Error_Code = error_code;
     
            response.done = 1;
     
            // send struct
            if (send(socket, &response, sizeof(RESPONSE), 0) == -1)
            {
                perror("send");
                printf("SEND ACK for append file failed");
                return;
            }
        }
     
        // receive data from client / naming server in a buffer based method (using the request struct)
        while (true)
        {
            REQUEST *request = (REQUEST *)malloc(sizeof(REQUEST));
            if (RECV(socket, request, sizeof(REQUEST), 0) == -1)
            {
                perror("RECV");
                return;
            }
     
            printf("Received: %s\n", request->Request_Data);
     
            // write data to file
            if (fprintf(file, "%s", request->Request_Data) < 0)
            {
                perror("fprintf");
                error_code = OP500;
                break;
            }
     
            if (request->done == 1)
            {
                break;
            }
        }
     
        RESPONSE response = {0};
        response.FLAGS = 0;
        response.CMD = 1;
        // strcpy(response->Storage_IP, get_ip());
        // response->Storage_Port = ss_cl_port;
        response.Error_Code = error_code;
        strcpy(response.Response_Data, "");
        response.done = 1;
     
        // send struct
        if (send(socket, &response, sizeof(RESPONSE), 0) == -1)
        {
            perror("send");
            printf("SEND ACK for append file failed");
            return;
        }
     
        fclose(file);
        printf("File appended successfully\n");
     
        return;
    }
     
    // file info
    void file_info(char *filepath, int socket)
    {
        int error_code = OPDONE;
        // create true path from relative path
        char true_path[PATH_MAX];
        char converted[PATH_MAX];
        strcpy(true_path, storage_dir);
        // strcat(true_path, "/");
        strcat(true_path, filepath);
        realpath(true_path, converted);
     
        if (debug)
            printf("Reading file: %s\n", converted);
     
        char BUFFER[MAX_BUFFER];
     
        // create the file metadata
        struct stat file_stat;
        if (stat(converted, &file_stat) == -1)
        {
            perror("stat");
            error_code = OP404;
        }
        else
        {
            // Assuming BUFFER is a char array
            size_t offset = 0;
            size_t remaining = MAX_BUFFER - 1; // Define BUFFER_SIZE as the total size of BUFFER
     
            // File name from stat
            int n = snprintf(BUFFER + offset, remaining, "File Name: %s\n", get_filename(converted));
            if (n > 0 && n < remaining)
            {
                offset += n;
                remaining -= n;
            }
     
            // File size
            n = snprintf(BUFFER + offset, remaining, "File Size: %lld bytes\n", file_stat.st_size);
            if (n > 0 && n < remaining)
            {
                offset += n;
                remaining -= n;
            }
     
            // Access time
            n = snprintf(BUFFER + offset, remaining, "Last Access Time: %s", ctime(&file_stat.st_atime));
            if (n > 0 && n < remaining)
            {
                offset += n;
                remaining -= n;
            }
     
            // Modified time
            n = snprintf(BUFFER + offset, remaining, "Last Modified Time: %s", ctime(&file_stat.st_mtime));
            if (n > 0 && n < remaining)
            {
                offset += n;
                remaining -= n;
            }
     
            // Permissions
            n = snprintf(BUFFER + offset, remaining, "File Permissions: %o\n", file_stat.st_mode);
            if (n > 0 && n < remaining)
            {
                offset += n;
                remaining -= n;
            }
     
            if (debug)
                printf("File info:\n%s\n", BUFFER);
     
            // if (BUFFER == NULL)
            //     error_code = OP500;
        }
     
        // send data on socket to client / naming server with a buffer based method (using the response struct)
        // send done flag
        RESPONSE response = {0};
        response.FLAGS = 0;
        response.CMD = 1;
        // strcpy(response->Storage_IP, get_ip());
        // response->Storage_Port = ss_cl_port;
        response.Error_Code = error_code;
        strcpy(response.Response_Data, BUFFER);
        response.done = 1;
     
        // send struct
        if (send(socket, &response, sizeof(RESPONSE), 0) == -1)
        {
            perror("send");
            printf("SEND ACK for file info failed");
            return;
        }
     
        if (debug)
            printf("File info sent\n");
     
        return;
    }
     
    void stream_file(char *filepath, int socket)
    {
        // create true path from relative path
        char true_path[PATH_MAX];
        char converted[PATH_MAX];
        strcpy(true_path, storage_dir);
        // strcat(true_path, "/");
        strcat(true_path, filepath);
        realpath(true_path, converted);
     
        if (debug)
            printf("Streaming file: %s\n", converted);
     
        FILE *file = fopen(converted, "rb");
        if (!file)
        {
            perror("File open failed");
            RESPONSE response = {0};
            response.CMD = STREAM;
            response.Error_Code = OP404;
            response.done = 1;
            memset(response.Response_Data, 0, sizeof(response.Response_Data));
            send(socket, &response, sizeof(RESPONSE), 0);
            return;
        }
     
        RESPONSE response;
        size_t bytes_read;
     
        while (true)
        {
            // read in chunks of MAX_BUFFER
            bytes_read = fread(response.Response_Data, 1, sizeof(response.Response_Data), file);
            if (bytes_read == 0)
            {
                if (feof(file))
                {
                    break;
                }
                else
                {
                    perror("fread");
                    fclose(file);
                    return;
                }
            }
            response.CMD = STREAM;
            response.Error_Code = OPDONE;
            response.done = (bytes_read < sizeof(response.Response_Data)) ? 1 : 0;
            response.data_length = bytes_read;
     
            if (send(socket, &response, sizeof(RESPONSE), 0) <= -1)
            {
                perror("send");
                fclose(file);
                return;
            }
        }
     
        response.CMD = STREAM;
        response.Error_Code = OPDONE;
        response.done = 1;
        memset(response.Response_Data, 0, sizeof(response.Response_Data));
        if (send(socket, &response, sizeof(RESPONSE), 0) <= 0)
        {
            printf("Error sending response\n");
            perror("send");
            fclose(file);
            return;
        }
     
        fclose(file);
     
        if (debug)
            printf("File streamed successfully\n");
     
        return;
    }
     
    void FROM(int socket_ent, char *filepath, char *writepath, char *ip, int port)
    {
        int sock = socket(AF_INET, SOCK_STREAM, 0);
        if (sock == -1)
        {
            perror("Could not create socket");
            exit(EXIT_FAILURE);
        }
     
        struct sockaddr_in server_addr;
        server_addr.sin_family = AF_INET;
        server_addr.sin_port = htons(port);
        inet_pton(AF_INET, ip, &server_addr.sin_addr);
     
        if (connect(sock, (struct sockaddr *)&server_addr, sizeof(server_addr)) == -1)
        {
            perror(RED "Could not connect to server" reset);
        }
     
        // read from file
        int error_code = OPDONE;
        // create true path from relative path
        char true_path[PATH_MAX];
        char converted[PATH_MAX];
        strcpy(true_path, storage_dir);
     
        strcat(true_path, filepath);
        realpath(true_path, converted);
     
        if (debug)
            printf("Reading file: %s\n", converted);
     
        // open file
        FILE *file = fopen(converted, "r");
     
        if (file == NULL)
        {
            perror("File open failed");
            error_code = OP404;
     
            // create error struct
            RESPONSE response = {0};
            response.FLAGS = 0;
            response.CMD = 1;
            // response.Storage_Port = ss_cl_port;
            response.Error_Code = error_code;
            strcpy(response.Response_Data, "");
            response.done = 1;
     
            // send struct
            if (send(sock, &response, sizeof(RESPONSE), 0) == -1)
            {
                perror("send");
                close(sock);
     
                return;
            }
        }
     
        char buffer[MAX_BUFFER];
        int count = 1;
        // connect to the other storage server
     
        // // request a write on the other storage server
        REQUEST request = {0};
        request.CMD = WRITE;
        request.FLAGS = SYNC_FF;
        strcpy(request.path, writepath);
     
        if (send(sock, &request, sizeof(REQUEST), 0) == -1)
        {
            perror("send");
            return;
        }
     
        REQUEST resp = {0};
        while (fgets(buffer, MAX_BUFFER, file) != NULL)
        {
     
            resp.FLAGS = 0;
            resp.CMD = 1;
     
            strcpy(resp.Request_Data, buffer);
            if (debug)
                printf("Sending: %s\n", resp.Request_Data);
     
            resp.done = 0;
     
            // send struct
            if (send(sock, &resp, sizeof(REQUEST), 0) == -1)
            {
                perror("send");
                return;
            }
        }
     
        // REQUEST resp = {0};
        resp.FLAGS = 0;
        resp.CMD = 1;
        resp.done = 1;
     
        strcpy(resp.Request_Data, "");
     
        // // send struct
        if (send(sock, &resp, sizeof(REQUEST), 0) == -1)
        {
            perror("send");
            return;
        }
     
        fclose(file);
     
        if (debug)
            printf("File sent successfully\n");
     
        // get ack from the other storage server
        RESPONSE ack = {0};
        if (RECV(sock, &ack, sizeof(RESPONSE), 0) == -1)
        {
            perror("RECV");
            return;
        }
     
        // send ack to naming server
        CLIENT_ACK client_ack = {0};
        client_ack.done = 1;
        client_ack.Error_Code = ack.Error_Code;
     
        if (send(socket_ent, &client_ack, sizeof(CLIENT_ACK), 0) == -1)
        {
            perror("send");
            return;
        }
     
        if (debug)
            printf("Ack sent successfully\n");
     
        return;
    }
     
    void *nm_request_handler(void *arg)
    {
        // Enable cancellation
        pthread_setcancelstate(PTHREAD_CANCEL_ENABLE, NULL);
        pthread_setcanceltype(PTHREAD_CANCEL_DEFERRED, NULL);
     
        // Cleanup handler
        // pthread_cleanup_push((void *)cleanup_naming_server, NULL);
     
        char command[MAX_BUFFER];
        int tries = 0;
     
        while (1)
        {
            memset(command, 0, MAX_BUFFER);
     
            REQUEST req = {0};
     
            // read from naming server
            // && RECV()<SIZEOF(REQUEST)
            if (RECV(socket_ss_nm, &req, sizeof(REQUEST), MSG_WAITALL) < 0)
            {
                perror("RECV");
                if (tries < MAX_RETRIES)
                {
                    tries++;
                    sleep(tries);
                }
                else
                {
                    fprintf(stderr, "Naming server disconnected\n");
                    handle_termination(0);
                }
            }
            else
            {
                tries = 0;
            }
     
            if (debug)
            {
                printf("Received request from naming server\n");
                printf("CMD: %d\n", req.CMD);
                printf("FLAGS: %d\n", req.FLAGS);
                printf("PATH: %s\n", req.path);
                printf("DATA: %s\n", req.Request_Data);
            }
     
            // play_beep();
            // switch for read, write, delete, init
            switch (req.CMD)
            {
            case READ:
                read_file(req.path, socket_ss_nm);
                break;
            case WRITE:
                write_file(req.path, socket_ss_nm);
                break;
            case DELETE:
                delete_file(req.path, socket_ss_nm);
                break;
            case CREATE:
                if (req.FLAGS == 1)
                    create_dir(req.path, socket_ss_nm);
                else
                    create_file(req.path, socket_ss_nm);
                break;
            case INTER_FROM:
                FROM(socket_ss_nm, req.path, req.path2, req.Request_Data, req.write_port);
                break;
            // case INTER_TO:
            //     TO(req.path, socket_ss_nm);
            //     break;
            default:
                fprintf(stderr, RED"Invalid command received from naming server\n"reset);
                break;
            }
        }
     
        return NULL;
    }
     
    void get_client_ip(int sock, char *ip_str, size_t ip_str_len)
    {
        struct sockaddr_in addr;
        socklen_t addr_len = sizeof(addr);
     
        if (getpeername(sock, (struct sockaddr *)&addr, &addr_len) == -1)
        {
            perror("getpeername");
            strncpy(ip_str, "Unknown", ip_str_len);
            return;
        }
     
        if (inet_ntop(AF_INET, &addr.sin_addr, ip_str, ip_str_len) == NULL)
        {
            perror("inet_ntop");
            strncpy(ip_str, "Unknown", ip_str_len);
        }
    }
     
    void *handle_client(void *arg)
    {
        // Enable cancellation
        pthread_setcancelstate(PTHREAD_CANCEL_ENABLE, NULL);
        pthread_setcanceltype(PTHREAD_CANCEL_DEFERRED, NULL);
     
        // Cleanup handler
        // pthread_cleanup_push((void *)cleanup_naming_server, NULL);
     
        int sock = *((int *)arg);
        if (debug)
            printf(LIGHT_MAGENTA_COLOR"Handling client request on socket %d\n"reset, sock);
     
        char client_ip[INET_ADDRSTRLEN];
     
        // Get the client's IP address
        get_client_ip(sock, client_ip, sizeof(client_ip));
     
        REQUEST req = {0};

     
        if (RECV(sock, &req, sizeof(REQUEST), 0) == -1)
        {
            perror("RECV");
            return NULL;
        }
     
        if (debug)
            printf(YELLOW_COLOR"Received request from client\n"reset);
     
        // print all request contents
        if (debug)
        {
            printf("CMD: %d\n", req.CMD);
            printf("FLAGS: %d\n", req.FLAGS);
            printf("PATH: %s\n", req.path);
            printf("DATA: %s\n", req.Request_Data);
            printf("PORT: %d\n", req.write_port);
        }
     
        // play beep sound
        // play_beep();
        // switch for read, write, delete, init
        switch (req.CMD)
        {
        case READ:
            read_file(req.path, sock);
            break;
        case WRITE:
            if (req.FLAGS == SYNC_FF)
                write_file(req.path, sock); // send ack to client
            else if (req.FLAGS == ASYNC_FF)
                async_write_file(req.path, socket_ss_watchdog, client_ip, req.write_port); // send ack to NM via watchdog_socket
            break;
        case DELETE:
            if (req.FLAGS == 1)
                delete_dir(req.path, sock);
            else
                delete_file(req.path, sock);
            break;
        case INFO:
            file_info(req.path, sock);
            break;
        case STREAM:
            stream_file(req.path, sock);
            break;
        case INTER_FROM:
            FROM(sock, req.path, req.path2, req.Request_Data, req.write_port);
            break;
        case 0:
            handle_termination(0);
            break;
        default:
            fprintf(stderr, "Invalid command received from client\n");
            break;
        }
     
        free(arg);
     
        return NULL;
    }
     
    void *client_request_handler(void *arg)
    {
        pthread_setcancelstate(PTHREAD_CANCEL_ENABLE, NULL);
        pthread_setcanceltype(PTHREAD_CANCEL_DEFERRED, NULL);
     
        int server_fd, new_socket;
        struct sockaddr_in server_addr, client_addr;
        socklen_t addr_len = sizeof(struct sockaddr_in);
        // socklen_t server_addr_len = sizeof(server_addr);
     
        // Create socket
        server_fd = socket(AF_INET, SOCK_STREAM, 0);
        if (server_fd == -1)
        {
            perror("Could not create socket");
            exit(EXIT_FAILURE);
        }
     
        // Prepare the sockaddr_in structure
        server_addr.sin_family = AF_INET;
        server_addr.sin_addr.s_addr = INADDR_ANY;
        server_addr.sin_port = htons(ss_cl_port);
     
        // Bind the socket
        if (bind(server_fd, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0)
        {
            perror("Bind failed");
            close(server_fd);
            exit(EXIT_FAILURE);
        }
     
        // Listen for incoming connections
        if (listen(server_fd, 10 * MAX_CLIENTS) < 0)
        {
            perror("Listen failed");
            close(server_fd);
            exit(EXIT_FAILURE);
        }
     
        // Get the dynamically allocated port number
        if (getsockname(server_fd, (struct sockaddr *)&server_addr, &addr_len) == -1)
        {
            perror("getsockname failed");
            close(server_fd);
            exit(EXIT_FAILURE);
        }
     
        printf("Storage Server listening for clients on port %d\n", (int)ntohs(server_addr.sin_port));
     
        // Accept and incoming connection
        while ((new_socket = accept(server_fd, (struct sockaddr *)&client_addr, &addr_len)))
        {
            printf("Connection accepted from %s:%d\n", inet_ntoa(client_addr.sin_addr), ntohs(client_addr.sin_port));
     
            // pthread_t client_thread;
     

            pthread_t req_handler;
            int *sock_p = (int *)malloc(sizeof(int));
            *sock_p = new_socket;
            if (pthread_create(&req_handler, NULL, handle_client, (void *)sock_p) < 0)
            {
                perror("Could not create thread");
                continue;
            }
            // nclients++;
            pthread_detach(req_handler);
            printf("Handler assigned\n");
        }
     
        if (new_socket < 0)
        {
            perror("Accept failed");
            close(server_fd);
            exit(EXIT_FAILURE);
        }
     
        close(server_fd);
     
        free(arg);
     
        return NULL;
    }
     
    void *watchdog_function(void *arg)
    {
        pthread_setcancelstate(PTHREAD_CANCEL_ENABLE, NULL);
        pthread_setcanceltype(PTHREAD_CANCEL_DEFERRED, NULL);
     
        // Cleanup handler
        // pthread_cleanup_push((void *)cleanup_watchdog, NULL);
     
        // connect to naming server on watchdog socket
        socket_ss_watchdog = socket(AF_INET, SOCK_STREAM, 0);
     
        if (socket_ss_watchdog == -1)
        {
            perror("socket");
            return NULL;
        }
     
        struct sockaddr_in ns_addr;
        memset(&ns_addr, 0, sizeof(ns_addr));
        ns_addr.sin_family = AF_INET;
        ns_addr.sin_addr.s_addr = inet_addr(ns_ip);
        ns_addr.sin_port = htons(ns_watch_port);
     
        if (connect(socket_ss_watchdog, (struct sockaddr *)&ns_addr, sizeof(ns_addr)) == -1)
        {
            perror("connect");
            close(socket_ss_watchdog);
            return NULL;
        }
     
        if (debug)
            printf("Watchdog Active\n");
     
        while (1)
        {
            // send storage struct to the naming server every 5 seconds
            CLIENT_ACK ss = {0};
            // strcpy(ss->ip, get_ip());
            ss.done = 0;
            ss.Error_Code = 0;
     
            // send struct to naming server
            if (send(socket_ss_watchdog, &ss, sizeof(CLIENT_ACK), 0) == -1)
            {
     
                // perror("send");
                printf("Naming server connection lost\n");
                close(socket_ss_watchdog);
                handle_termination(0);
            }
     
            // receive response from naming server
            CLIENT_ACK res = {0};
            if (RECV(socket_ss_watchdog, &res, sizeof(CLIENT_ACK), 0) == -1)
            {
                // perror("RECV");
                printf("Naming server connection lost\n");
                close(socket_ss_watchdog);
                handle_termination(0);
            }
     
            if (debug)
                printf("Received response from naming server\n");
     
            sleep(TIME_BETWEEN_PINGS);
        }
    }
     
    int main(int argc, char *argv[])
    {
        // play_beep();
        // sleep(0.5);
        // play_beep();
        // sleep(0.2);
        // play_beep();
        // play_beep();
     
        // handle termination signals
        signal(SIGINT, handle_termination);
        signal(SIGTSTP, handle_termination);
     
        // parse command line arguments and set global variables
        parse_args(argc, argv);
     
        // initalized storage server
        if (init_storage_server(storage_dir))
        {
            fprintf(stderr, "Failed to initialize storage server\n");
            exit(EXIT_FAILURE);
        }
     
        // create threads for watchdog, naming server connection and client connection
        if (pthread_create(&watchdog_thread, NULL, watchdog_function, NULL))
        {
            perror("Failed to create heartbeat thread");
            exit(1);
        }
        if (pthread_create(&client_connection, NULL, client_request_handler, NULL))
        {
            perror("Failed to create client connection thread");
            exit(1);
        }
        if (pthread_create(&ns_connection, NULL, nm_request_handler, NULL) != 0)
        {
            perror("Failed to create naming server connection thread");
            exit(1);
        }
     
        pthread_join(watchdog_thread, NULL);
        pthread_join(client_connection, NULL);
        pthread_join(ns_connection, NULL);
     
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
     