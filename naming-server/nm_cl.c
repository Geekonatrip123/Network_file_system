#include "nheaders.h"

int nclients = 0;
pthread_t client_threads[MAX_CLIENTS];

typedef struct ClientInfo
{
    int sockfd;
    int clientID;
    char ip[INET_ADDRSTRLEN];
} ClientInfo;

void close_threads()
{
    for(int i=0; i<nclients; i++)
    {
        pthread_join(client_threads[i], NULL);
    }
}

void *handle_client(void * client_desc) {
    // int sock = *(int *)socket_desc;
    ClientInfo * clinf = (ClientInfo * )client_desc;
    int cid = clinf->clientID;
    int sock = clinf->sockfd;
    char ip[INET_ADDRSTRLEN];
    strcpy(ip, clinf->ip);
    int read_size;
    REQUEST req;
    printf("hey about to start reading\n");
    // Receive a message from client
    while ((read_size = recv(sock, &req, sizeof(req), MSG_WAITALL)) > 0) {
        // Send the message back to client
        printf("Received request from client %s\n", ip);
        // for (int i = 0; i < req.argc; i++) {
        //     printf("Argument %d: %s\n", i, req.arguments[i]);
        // }
        printf("cmd : %d\n", req.CMD);
        printf("flag: %d\n", req.FLAGS);
        printf("path: %s\n", req.path);
        printf("data: %s\n", req.Request_Data);
        printf("done: %d\n", req.done);
        RESPONSE res;
        // res.done = 1;
        // if (send(sock, (void*)&res, sizeof(res), 0) < 0) {
        //     perror("Send failed");
        // } else {
        //     printf("Acknowledgement of sent to client %s\n", ip);
        // }

        if (req.CMD == READ || req.CMD == INFO || req.CMD == STREAM) {
            handle_read(sock, req.path, req.CMD);
        } else if (req.CMD == WRITE) {
            handle_write(sock, req.path);
        }
        else if(req.CMD==CREATE)
        {
            handle_create(sock, req.path, req.FLAGS);
        }
        else if(req.CMD==DELETE)
        {
            handle_delete(sock, req.path);
        }
        else if(req.CMD==LIST)
        {
            handle_list(sock, req.path);
        }
        else if(req.CMD==COPY)
        {
            handle_copy(sock, req.path, req.Request_Data);
        }

    }

    if (read_size == 0) {
        printf("Client % d disconnected\n", cid);
    } else if (read_size == -1) {
        perror("Recv failed in client");
    }

    free(client_desc);
    close(sock);
    return NULL;
}

void * client_listener(void * arg)
{
    int server_fd, new_socket;
    struct sockaddr_in server_addr, client_addr;
    socklen_t addr_len = sizeof(struct sockaddr_in);
    // socklen_t server_addr_len = sizeof(server_addr);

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

    // Listen for incoming connections
    if (listen(server_fd, MAX_CLIENTS) < 0) {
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

    printf("Naming Server listening for clients on port %d\n", (int)ntohs(server_addr.sin_port));

    // Accept and incoming connection
    while ((new_socket = accept(server_fd, (struct sockaddr *)&client_addr, &addr_len)) && nclients<MAX_CLIENTS) {
        printf("Connection accepted from %s:%d\n", inet_ntoa(client_addr.sin_addr), ntohs(client_addr.sin_port));

        // pthread_t client_thread;

        ClientInfo * new_client = (ClientInfo*)malloc(sizeof(ClientInfo));
        new_client->sockfd = new_socket;
        new_client->clientID = nclients;
        strcpy(new_client->ip, inet_ntoa(client_addr.sin_addr));

        if (pthread_create(&client_threads[nclients], NULL, handle_client, (void *)new_client) < 0) {
            perror("Could not create thread");
            continue;
        }
        nclients++;
        printf("Handler assigned\n");
    }

    if (new_socket < 0) {
        perror("Accept failed");
        close(server_fd);
        exit(EXIT_FAILURE);
    }

    close(server_fd);
    close_threads();
    return NULL;
}
