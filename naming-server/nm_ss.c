#include "nheaders.h"

pthread_mutex_t storage_lock = PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t storage_cond = PTHREAD_COND_INITIALIZER;
pthread_cond_t backup_cond = PTHREAD_COND_INITIALIZER;

int num_storage_servers = 0;
pthread_t storage_threads[MAX_STORAGE_SERVERS];
pthread_t backup_thread;
StorageServer storage_servers[MAX_STORAGE_SERVERS];

typedef struct {
    char ip[INET_ADDRSTRLEN];
    int port;
    int sock;
} thread_arg;

void *backup_handler(void *arg) {
    while (num_storage_servers < 3) {
        pthread_mutex_lock(&storage_lock);
        pthread_cond_wait(&backup_cond, &storage_lock);
        pthread_mutex_unlock(&storage_lock);
    }
    printf("Starting backup thread\n");
    while (true) {
        printf("Initiating backup\n");
        a_backup_dfs();
        printf("Backup done\n");
        sleep(5);
    }
}

// sending to ss funcs

int send_ss_delete(char *path, int ssid) {
    printf("Sending Delete request to storage server\n");
    if(ssid==-1) return 1;
    if (!storage_servers[ssid].in_use) {
        return 0;
    }
    int sock = storage_servers[ssid].sock;
    REQUEST req;
    req.CMD = DELETE;
    strcpy(req.path, path);
    printf("path: %s\n", req.path);
    if (send(sock, (void *)&req, sizeof(req), 0) == -1) {
        perror("Send failed");
        return 0;
    }
    printf("Delete request sent to storage server from naming server\n");
    printf("Path: %s\n", path);
    printf("Socket used: %d\n", sock);
    RESPONSE ack;
    RECV(sock, &ack, sizeof(ack), 0);
    if(ack.Error_Code!=0)
    {
        printf("Error in deleting\n");
        return 0;
    }
    printf("File deleted\n");
    return 1;
    // return 1;
}

int send_ss_create(char *path, int ssid, int ftype) {
    if(ssid==-1) return 1;
    printf("Creating %s on %d\n", path, ssid);
    if (!storage_servers[ssid].in_use) {
        return 0;
    }
    int sock = storage_servers[ssid].sock;
    REQUEST req;
    req.CMD = CREATE;
    req.FLAGS = ftype;
    strcpy(req.path, path);
    if (send(sock, (void *)&req, sizeof(req), 0) == -1) {
        perror("Send failed");
        return 0;
    }
    printf("Create request sent to storage server from naming server\n");
    RESPONSE ack;
    RECV(sock, &ack, sizeof(ack), 0);
    if(ack.Error_Code!=0)
    {
        printf("Error in creating\n");
        return 0;
    }
    printf("File created\n");
    return 1;
}

int send_ss_inter(char *path, char *path2, int ss1, int ss2) {
    printf(BLU "inside ss_inter %s; %s; %d; %d\n" RESET_COLOR, path, path2, ss1, ss2);
    if (ss1 == -1 || ss2 == -1) {
        return 0;
    }
    if (!storage_servers[ss1].in_use || !storage_servers[ss2].in_use) {
        return 0;
    }
    int sock1 = socket(AF_INET, SOCK_STREAM, 0);
    if (sock1 == -1) {
        perror("Could not create socket");
        return 0;
    }
    struct sockaddr_in addr1;
    addr1.sin_family = AF_INET;
    addr1.sin_port = htons(storage_servers[ss1].c_port);
    addr1.sin_addr.s_addr = inet_addr(storage_servers[ss1].ip);
    if (connect(sock1, (struct sockaddr *)&addr1, sizeof(addr1)) < 0) {
        perror("Connect failed");
        return 0;
    }
    REQUEST req;
    req.CMD = INTER_FROM;
    strcpy(req.path, path);
    strcpy(req.path2, path2);
    strcpy(req.Request_Data, storage_servers[ss2].ip);
    req.FLAGS = storage_servers[ss2].c_port;
    strcpy(req.path, path);
    req.write_port = storage_servers[ss2].c_port;
    printf("Sending to %s:%d\n", storage_servers[ss1].ip, storage_servers[ss1].c_port);
    printf("req.path req.path2 req.Request_Data req.write_port: %s %s %s %d\n", req.path, req.path2, req.Request_Data, req.write_port);
    if (send(sock1, (void *)&req, sizeof(req), 0) == -1) {
        perror("Send failed");
        return 0;
    }
    printf("Inter read request sent to storage server from naming server\n");
    CLIENT_ACK ack;
    if (RECV(sock1, &ack, sizeof(ack), 0) < 0) {
        perror("Recv failed");
        return 0;
    }
    if (ack.Error_Code != 0) {
        printf("Error in inter read\n");
        return 0;
    }
    printf("Inter read successful\n");
    return 1;
}

int read_tmp(char * path, char * nf)
{
    if(!is_valid_pathname(path))
    {
        return 0;
    }
    f_info * fp = get_file_pointer(path);
    if(!fp) return 0;
    int ssid = fp->ssid;
    int sock = storage_servers[ssid].sock;
    if(!storage_servers[ssid].in_use) return 0;
    pthread_rwlock_rdlock(&(fp->flock));
    // snprintf(nf, MAX_LEN,"%llu\0",  (((uint64_t)time(NULL))<<32) | rand());
    REQUEST req;
    req.CMD = RB;
    strcpy(req.path, path);
    send(sock, &req, sizeof(req), 0);
    RESPONSE response;
    int ret = recv_file(sock, nf);
    pthread_rwlock_unlock(&(fp->flock));
    return ret;
}

int write_tmp(char * path, char * nf, int sock)
{
    if(!is_valid_pathname(path))
    {
        return 0;
    }

}

int send_ss_copy(char * path1, char * path2, int ssid)
{
    if (!storage_servers[ssid].in_use) {
        return 0;
    }
    int sock = storage_servers[ssid].sock;
    REQUEST req;
    req.CMD = COPY;
    // req.FLAGS = ftype;
    strcpy(req.path, path1);
    strcpy(req.Request_Data, path2);
    if (send(sock, (void *)&req, sizeof(req), 0) == -1) {
        perror("Send failed");
        return 0;
    }
    printf("Copy request sent to storage server from naming server\n");
    return 1;
}

int create_backup(char * path, int ssid, int bss)
{

}

void *handle_server(void *arg) {
    thread_arg *targ = (thread_arg *)arg;
    int sock = targ->sock;

    struct timeval timeout;
    timeout.tv_sec = 6;
    timeout.tv_usec = 0;


    StorageServer server;
    int bytes_received;
    // read the server details
    if ((bytes_received = RECV(sock, (void *)&server, sizeof(server), 0)) < 0) {
        if (errno == EAGAIN || errno == EWOULDBLOCK) {
            printf("Storage Server timed out\n");
        } else {
            perror("Recv failed");
        }
        close(sock);
        return NULL;
    }
    strcpy(server.ip, targ->ip);
    server.nm_port = targ->port;
    server.in_use = 1;
    server.sock = sock;
    pthread_mutex_lock(&storage_lock);
    storage_servers[num_storage_servers++] = server;
    printf("Socket: %d\n", sock);
    for (int i = 0; i < server.num_dirs; ++i) {
        add_path(server.dirs[i], 1);
        f_info * fp = get_file_pointer(server.dirs[i]);
        fp->ssid = num_storage_servers-1;
        fp->last_modified = time(NULL);
    }
    for (int i = 0; i < server.num_files; ++i) {
        f_info * chk = get_file_pointer(server.files[i]);
        if (chk) {
            printf("%s exists\n", chk->pname);
            chk->ssid = num_storage_servers-1;
            continue;
        }
        add_path(server.files[i], 0);
        f_info * fp = get_file_pointer(server.files[i]);
        fp->ssid = num_storage_servers-1;
        fp->last_modified = time(NULL);
    }
    pthread_cond_signal(&storage_cond);
    pthread_cond_signal(&backup_cond);
    pthread_mutex_unlock(&storage_lock);
        

    printf("Storage server %s:%d registered\n", server.ip, server.nm_port);
    printf("Number of files in storage server: %d\n", server.num_files);
    printf("Number of directories in storage server: %d\n", server.num_dirs);
    REQUEST req;
    req.done = 1;
    int alive_sock = socket(AF_INET, SOCK_STREAM, 0);
    if (alive_sock == -1) {
        perror("Could not create socket");
        close(sock);
        return NULL;
    }
    struct sockaddr_in alive_addr;
    alive_addr.sin_family = AF_INET;
    alive_addr.sin_port = htons(0);
    alive_addr.sin_addr.s_addr = INADDR_ANY;
    if (bind(alive_sock, (struct sockaddr *)&alive_addr, sizeof(alive_addr)) < 0) {
        perror("Bind failed");
        close(sock);
        close(alive_sock);
        return NULL;
    }
    if (listen(alive_sock, 1) < 0) {
        perror("Listen failed");
        close(sock);
        close(alive_sock);
        return NULL;
    }
    socklen_t addr_len = sizeof(struct sockaddr_in);
    if (getsockname(alive_sock, (struct sockaddr *)&alive_addr, &addr_len) == -1) {
        perror("getsockname failed");
        close(sock);
        close(alive_sock);
        return NULL;
    }
    req.FLAGS = ntohs(alive_addr.sin_port);
    if (send(sock, (void *)&req, sizeof(req), 0) == -1) {
        perror("Send failed");
        close(sock);
        close(alive_sock);
        return NULL;
    }
    printf("New port for checking storage server: %d\n", req.FLAGS);
    int new_sock;
    if ((new_sock = accept(alive_sock, NULL, NULL)) < 0) {
        perror("Accept failed");
        close(sock);
        close(alive_sock);
        return NULL;
    }

    /*if (send(sock, (void *)&req, sizeof(req), MSG_NOSIGNAL) == -1) {
        perror("Send failed");
        close(sock);
        return NULL;
    }
    
    printf("Acknowledgement sent to storage server\n");*/
    if (setsockopt(new_sock, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)) < 0) {
        perror("setsockopt failed");
        close(sock);
        return NULL;
    }
    CLIENT_ACK ack;
    ack.done = 0;
    ack.Error_Code = 0;
    printf("Waiting for alive messages from storage server\n");
    while (true) {
        if ((bytes_received = RECV(new_sock, (void *)&ack, sizeof(ack), 0)) < 0) {
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                printf("Storage Server timed out\n");
            } else {
                perror("Recv failed");
            }
            storage_servers[num_storage_servers-1].in_use = 0;
            free(arg);
            close(sock);
            return NULL;
        }
        if (bytes_received == 0 || ack.done || ack.Error_Code) {
            printf("Storage server %s:%d disconnected\n", server.ip, server.nm_port);
            storage_servers[num_storage_servers-1].in_use = 0;
            free(arg);
            close(sock);
            printf("ack.done: %d\n", ack.done);
            printf("ack.Error_Code: %d\n", ack.Error_Code);
            return NULL;
        }
        if (ack.done == 3) {
            printf("Got ack about write from storage server. Sending to client\n");
            // create a new socket with ack.IP and ack.port and send the ack to client
            int client_sock = socket(AF_INET, SOCK_STREAM, 0);
            if (client_sock == -1) {
                perror("Could not create socket");
                close(sock);
                return NULL;
            }
            struct sockaddr_in client_addr;
            client_addr.sin_family = AF_INET;
            client_addr.sin_port = htons(ack.port);
            client_addr.sin_addr.s_addr = inet_addr(ack.IP);
            if (connect(client_sock, (struct sockaddr *)&client_addr, sizeof(client_addr)) < 0) {
                perror("Connect failed");
                close(sock);
                close(client_sock);
                return NULL;
            }
            ack.done = 1;
            ack.Error_Code = OPDONE;
            if (send(client_sock, (void *)&ack, sizeof(ack), 0) == -1) {
                perror("Send failed");
                close(sock);
                close(client_sock);
                return NULL;
            }
            close(client_sock);
            printf("Sent ack to client\n");
        }
        printf("Received alive message from storage server\n");
        ack.done = 0;
        ack.Error_Code = 0;
        if (send(new_sock, (void *)&ack, sizeof(ack), 0) == -1) {
            perror("Send failed");
            close(sock);
            return NULL;
        }
        printf("Sent alive message to storage server\n");
    }

    free(arg);
    return NULL;
}

void *storage_listener(void *arg) {
    int server_fd, new_socket;
    struct sockaddr_in server_addr, client_addr;
    thread_arg *targ = NULL;
socklen_t addr_len = sizeof(struct sockaddr_in);

    // Create socket
    server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd == -1) {
        perror("Could not create socket");
        exit(EXIT_FAILURE);
    }

    // Prepare the sockaddr_in structure
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(0);

    // Bind the socket
    if (bind(server_fd, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0) {
        perror("Bind failed");
        close(server_fd);
        exit(EXIT_FAILURE);
    }

    // Listen
    if (listen(server_fd, MAX_STORAGE_SERVERS) < 0) {
        perror("Listen failed");
        close(server_fd);
        exit(EXIT_FAILURE);
    }

    // Get the dynamically allocated port number
    if (getsockname(server_fd, (struct sockaddr *)&server_addr, &addr_len) == -1) {
        perror("getsockname failed");
        close(server_fd);
        exit(EXIT_FAILURE);
    }

    printf("Naming Server listening for storage servers on port %d\n", (int)ntohs(server_addr.sin_port));
    int cur = 0;
    // Accept incoming connections
    while ((new_socket = accept(server_fd, (struct sockaddr *)&client_addr, &addr_len)) > 0) {
        printf("Connection accepted from %s:%d\n", inet_ntoa(client_addr.sin_addr), ntohs(client_addr.sin_port));
        targ = malloc(sizeof(thread_arg));
        targ->sock = new_socket;
        targ->port = ntohs(client_addr.sin_port);
        strcpy(targ->ip, inet_ntoa(client_addr.sin_addr));
        if (pthread_create(&storage_threads[cur++], NULL, handle_server, (void *)targ) < 0) {
            perror("Could not create thread");
            exit(EXIT_FAILURE);
        }
    }

    if (new_socket < 0) {
        perror("Accept failed");
        close(server_fd);
        exit(EXIT_FAILURE);
    }

    close(server_fd);
    for (int i = 0; i < num_storage_servers; i++) {
        pthread_join(storage_threads[i], NULL);
    }
    return NULL;
}
