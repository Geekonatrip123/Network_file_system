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
// #include <vlc/vlc.h>

#include "header.h"
int count = 0;
sem_t write_sem;

void *async_write_to_ss(void *arg)
{
    async_write_data *data = (async_write_data *)arg;
    if (!data || !data->saveptr || !data->path)
    {
        fprintf(stderr, "Invalid argument passed to async_write_to_ss.\n");
        return NULL;
    }

    // Create a socket for receiving acknowledgment
    int list_sock = socket(AF_INET, SOCK_STREAM, 0);
    if (list_sock < 0)
    {
        perror("[-]Socket creation failed");
        return NULL;
    }

    struct sockaddr_in server_addr;
    socklen_t addr_len = sizeof(server_addr);

    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(0); // Bind to any available port
    server_addr.sin_addr.s_addr = INADDR_ANY;

    // Bind the socket
    if (bind(list_sock, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0)
    {
        perror("[-]Socket bind failed");
        close(list_sock);
        return NULL;
    }

    if (listen(list_sock, 1) < 0)
    {
        perror("Listen failed");
        close(list_sock);
        return NULL;
    }

    // Get the dynamically allocated port number
    if (getsockname(list_sock, (struct sockaddr *)&server_addr, &addr_len) == -1)
    {
        perror("getsockname failed");
        close(list_sock);
        return NULL;
    }

    int RECV_PORT = ntohs(server_addr.sin_port);
    printf("PORT USED FOR RECEIVING IS %d\n", RECV_PORT);

    char saveptr[MAX_BUFFER_SIZE];
    strncpy(saveptr, data->saveptr, sizeof(saveptr) - 1); // Copy data safely
    saveptr[sizeof(saveptr) - 1] = '\0';                  // Ensure null termination

    int remaining = strlen(saveptr);
    int offset = 0;
    int sock_ss = data->sock_ss;

    // Prepare request
    REQUEST req;
    memset(&req, 0, sizeof(req)); // Initialize the struct
    req.write_port = RECV_PORT;
    req.CMD = 2;                  // Write command
    strcpy(req.path, data->path); // Safely copy path

    // // Send the write request
    // if (send(sock_ss, (void *)&req, sizeof(req), 0) < 0) {
    //     perror("Failed to send initial write request");
    //     close(list_sock);
    //     return NULL;
    // }

    while (remaining > 0)
    {

        strcpy(req.Request_Data, saveptr + offset);
        if (remaining < CHUNK_SIZE)
        {
            req.done = 1;
            strcat(req.path, "\0");
        }
        else
        {
            req.done = 0;
        }
        printf("Sending %s\n", req.Request_Data);
        int sent = send(sock_ss, (void *)&req, sizeof(req), 0);
        sent = strlen(req.Request_Data);

        remaining -= sent;
        offset += sent;
    }

    printf("Data sent to Storage Server.\n");

    close(sock_ss); // Close the storage server socket

    // Signal the semaphore to indicate write completion
    sem_post(&write_sem);

    // Accept acknowledgment
    struct sockaddr_in client_addr;
    int new_sock = accept(list_sock, (struct sockaddr *)&client_addr, &addr_len);
    if (new_sock < 0)
    {
        perror("Accept failed");
        close(list_sock);
        return NULL;
    }

    CLIENT_ACK ack;
    if (recv(new_sock, &ack, sizeof(ack), 0) <= 0)
    {
        perror("Failed to receive acknowledgment");
        close(new_sock);
        close(list_sock);
        return NULL;
    }

    if (!ack.Error_Code)
    {
        printf("Async write done.\n");
    }
    else
    {
        printf("Async Write Error: %d\n", ack.Error_Code);
    }

    close(new_sock);
    close(list_sock);

    return NULL;
}

int main()
{
    sem_init(&write_sem, 0, 0);
    // int RECV_ACK_PORT
    time_t strt, curr;
    int sock;
    struct sockaddr_in addr;
    socklen_t addr_size;
    int n;
    // int sock_ss;
    // int NS_PORT=argv[1];

    sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0)
    {
        perror(RED "101 : [-]Socket error" reset);
        exit(1);
    }
    printf("HELLOOO\n");
    printf(BLU "[+]TCP server socket created.\n" reset);
    //  printf("Enter NS Port:%d", NS_PORT);
    memset(&addr, '\0', sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(NS_PORT);
    addr.sin_addr.s_addr = inet_addr(IP_ADDRESS);
    printf("%s:%d", IP_ADDRESS, NS_PORT);
    while (connect(sock, (struct sockaddr *)&addr, sizeof(addr)) < 0)
    {
        perror(RED "101 : [-]Connection error" reset);
        printf(BLU "Trying to connect again in 3 seconds.\n" reset);
        sleep(3);
    }
    printf(BLU "Connected to the Naming Server.\n" reset);

    fd_set readfds;
    struct timeval timeout;

    printf(GRNB "\n=================- Client Started -=================" reset);

    char *buffer = (char *)malloc(MAX_BUFFER * sizeof(char));
    char *delim = "   \r\t";

    size_t size = MAX_BUFFER;
    size_t length = 0;
    char *saveptr;
    int c;

    while (1)
    {
        memset(buffer, 0, size);

        printf(BHCYN "\nEnter Command: " reset);

        length = 0;

        while ((c = getchar()) != '\n' && c != EOF)
        {
            // Resize buffer if needed
            if (length == size - 1)
            {
                size *= 2;
                char *newBuffer = (char *)realloc(buffer, size * sizeof(char));
                if (newBuffer == NULL)
                {
                    fprintf(stderr, RED "Memory reallocation failed\n" reset);
                    free(buffer);
                    return 1;
                }
                buffer = newBuffer;
            }

            buffer[length++] = (char)c;
        }

        buffer[length] = '\0';

        if (strcmp(buffer, "exit") == 0)
        {
            break;
        }
        else if (strcmp(buffer, "HELP") == 0)
        {
            printf(GRNB "\n====================== HELP ======================\n" reset BGRN "\n"

                        "1. READ <Path>\n"
                        "   - Read and display the contents of a file at the specified path.\n\n"

                        "2. WRITE <A/S> <Path> <Data>\n"
                        "   \n\n"

                        "3. INFO <Path>\n"
                        "   - Retrieve information about the file or directory at the specified path.\n\n"

                        "4. CREATE <F/D> <Path/Name\n"
                        "   - Create a new file (F) or directory (D) with the given name at the specified path.\n\n"

                        "5. DELETE <F/D> <Path>\n"
                        "   - Delete the file or directory at the specified path.\n\n"

                        "6. COPY <Source Path> <Destination Path>\n"
                        "   - Copy a file from the source path to the destination path.\n\n"

                        "7. LIST [Path]\n"
                        "   - List the contents of the specified directory.\n\n"

                        "8. STREAM [Path]\n"
                        "   - Stream an audio file from the specified path.\n\n"

                        "===================================================\n" reset);
        }
        else
        {
            REQUEST req;
            char *buffer_copy = strdup(buffer);
            char *tok = strtok_r(buffer_copy, delim, &saveptr);
            if (strcmp(tok, "READ") == 0)
            {
                req.CMD = 1; // Command ID for READ operation
                             // Check if the path is provided
                if (saveptr == NULL || strlen(saveptr) == 0)
                {
                    printf(RED "103 : Invalid Command Format. Missing file path.\nType 'HELP' for more input formats.\n" reset);
                    continue;
                }

                strncpy(req.path, saveptr, MAX_BUFFER - 1); // Prevent buffer overflow
                req.path[MAX_BUFFER - 1] = '\0';            // Null-terminate the string

                if (strlen(req.path) == 0)
                {
                    printf(RED "103 : Invalid Command Format. Empty file path.\n" reset);
                    continue;
                }
            }
            else if (strcmp(tok, "WRITE") == 0)
            {
                req.CMD = 2; // Set the command type to WRITE (2)

                // Tokenize to get the flag (A/S)
                tok = strtok_r(saveptr, delim, &saveptr);
                if (tok == NULL || strlen(tok) == 0)
                {
                    printf(RED "103 : Invalid Command Format. Missing flag (A/O).\nType 'HELP' for more input formats.\n" reset);
                    continue;
                }

                // Validate the flag (A or S)
                if (tok[0] == 'A')
                {
                    req.FLAGS = 0; // Async
                }
                else if (tok[0] == 'S')
                {
                    req.FLAGS = 1; // Sync
                }

                // Check if the path is provided

                if (saveptr == NULL || strlen(saveptr) == 0)
                {
                    printf(RED "103 : Invalid Command Format. Missing path.\nType 'HELP' for more input formats.\n" reset);
                    continue;
                }

                // Extract and store the path
                tok = strtok_r(saveptr, " \r\t\n", &saveptr);
                if (tok != NULL)
                {
                    strncpy(req.path, tok, MAX_BUFFER - 1); // Ensure the path fits in the buffer
                    req.path[MAX_BUFFER - 1] = '\0';        // Null-terminate the string
                }
                else
                {
                    printf(RED "103 : Invalid Command Format. Missing path.\n" reset);
                    continue;
                }
                // if (strlen(saveptr) > ASYNC_THRESHOLD)
                //   req.FLAGS = 0;
            }
            else if (strcmp(tok, "INFO") == 0)
            {
                req.CMD = 3;

                if (saveptr == NULL || strlen(saveptr) == 0)
                {
                    printf(RED "103 : Invalid Command Format. Missing file path.\nType 'HELP' for more input formats.\n" reset);
                    continue;
                }

                strncpy(req.path, saveptr, MAX_BUFFER - 1);
                req.path[MAX_BUFFER - 1] = '\0';
            }

            else if (strcmp(tok, "CREATE") == 0)
            {
                req.CMD = 4; // Command ID for CREATE operation

                // Extract the flag (File/Directory)
                tok = strtok_r(saveptr, delim, &saveptr);
                if (tok == NULL || strlen(tok) == 0)
                {
                    printf(RED "103 : Invalid Command Format. Missing flag (F/D).\nType 'HELP' for more input formats.\n" reset);
                    continue;
                }

                // Set the flag based on the command
                if (tok[0] == 'F')
                {
                    req.FLAGS = 0; // File flag
                }
                else if (tok[0] == 'D')
                {
                    req.FLAGS = 1; // Directory flag
                }

                strcpy(req.path, saveptr);
                //  printf("data here :-%s\n",req.path);
            }
            else if (strcmp(tok, "DELETE") == 0)
            {
                req.CMD = 5;
                strcpy(req.path, saveptr);
            }
            else if (strcmp(tok, "RMDIR") == 0)
            {
                req.CMD = 6;
                strcpy(req.path, saveptr);
            }
            else if (strcmp(tok, "COPY") == 0)
            {
                req.CMD = 6;

                // Get source path
                tok = strtok_r(saveptr, delim, &saveptr);
                if (tok == NULL || strlen(tok) == 0)
                {
                    printf(RED "103 : Invalid Command Format. Source path is missing.\nType 'HELP' for more input formats.\n" reset);
                    continue;
                }
                strcpy(req.path, tok); // source_path = req.path

                // Get destination path
                if (saveptr == NULL || strlen(saveptr) == 0)
                {
                    printf(RED "103 : Invalid Command Format. Destination path is missing.\nType 'HELP' for more input formats.\n" reset);
                    continue;
                }
                strcpy(req.Request_Data, saveptr); // dest_path = req.Request_Data
            }
            else if (strcmp(tok, "LIST") == 0)
            {
                req.CMD = 8;
                strcpy(req.path, saveptr);
            }
            else if (strcmp(tok, "STREAM") == 0)
            {
                req.CMD = 9;
                strcpy(req.path, saveptr);

                // continue;
            }
            else
            {
                printf(RED "104 : Invalid Command\n" reset);
                continue;
            }
            req.done = 1;

            printf("req sent is\n");
            printf("cmd: %d\npath: %s\n", req.CMD, req.path);

            if (send(sock, (void *)&req, sizeof(req), 0) != sizeof(req))
            {

                printf(REDHB "Server Disconnected\n" reset);
                exit(1);
            }

            printf(BLU "Request Package sent to NS.\n" reset);

            FD_ZERO(&readfds);
            FD_SET(sock, &readfds);
            timeout.tv_sec = 2;
            timeout.tv_usec = 0;

            int selectResult = select(sock + 1, &readfds, NULL, NULL, &timeout);

            if (selectResult == -1)
            {
                perror(RED "Error in select" reset);
                exit(1);
            }
            else if (selectResult == 0)
            {
                // Timeout occurred
                printf(RED "105: No response from NS within 2 seconds.\n" reset);
                close(sock);
                sock = socket(AF_INET, SOCK_STREAM, 0);
                if (sock < 0)
                {
                    perror(RED "101 : [-]Socket error" reset);
                    exit(1);
                }
                // printf(BLU "[+]TCP server socket created.\n" reset);
                memset(&addr, '\0', sizeof(addr));
                addr.sin_family = AF_INET;
                addr.sin_port = htons(NS_PORT);
                addr.sin_addr.s_addr = inet_addr(IP_ADDRESS);
                time(&strt);
                while (connect(sock, (struct sockaddr *)&addr, sizeof(addr)) < 0)
                {
                    time(&curr);
                    if (curr - strt > 7)
                    {
                        printf(REDHB "105: SERVER DISCONNECTED\n" reset);
                        exit(1);
                    }
                    perror(RED "101 : [-]Connection error" reset);
                    sleep(2);
                }
                continue;
            }

            RESPONSE resp;
            int r;

            while (1)
            {
                r = recv(sock, &resp, sizeof(RESPONSE), 0);
                if (r > 0)
                    break;
                if (r <= 0)
                {
                    printf(REDHB "Server Disconnected\n" reset);
                    exit(1);
                }
            }

            printf(BLU "Response Package Received from NS.\n" reset);
            if (resp.Error_Code != 0)
            {
                printf(RED "Error Code: %d\n" reset, resp.Error_Code);
                continue;
            }

            else if (resp.CMD == 1 || resp.CMD == 2 || resp.CMD == 3)
            {
                char *ip = resp.Storage_IP;
                int port = resp.Storage_Port;

                printf("%s\n", ip);
                printf("%d\n", port);

                int back_up_port1 = resp.BSS1_Port;
                int back_up_port2 = resp.BSS2_Port;

                int sock_ss, sock_ss1, sock_ss2;
                struct sockaddr_in addr_ss;
                struct sockaddr_in addr_ss1, addr_ss2;
                socklen_t addr_size_ss;
                char buffer_ss[1024];
                int n_ss;

                sock_ss = socket(AF_INET, SOCK_STREAM, 0);

                //  sock_ss1 = socket(AF_INET, SOCK_STREAM, 0);
                // sock_ss2 = socket(AF_INET, SOCK_STREAM, 0);

                if (sock_ss < 0)
                {
                    perror(RED "102 : [-]Socket error" reset);
                    exit(1);
                }
                printf(BLU "[+]TCP server socket created.\n" reset);

                memset(&addr_ss, '\0', sizeof(addr_ss));
                addr_ss.sin_family = AF_INET;
                addr_ss.sin_port = htons(port);
                addr_ss.sin_addr.s_addr = inet_addr(ip);

                //
                //  memset(&addr_ss1, 0, sizeof(addr_ss1));
                //  addr_ss1.sin_family = AF_INET;
                //  addr_ss1.sin_port = htons(back_up_port1);
                //  addr_ss1.sin_addr.s_addr = inet_addr(ip);
                //
                //  memset(&addr_ss2, 0, sizeof(addr_ss2));
                //  addr_ss2.sin_family = AF_INET;
                //  addr_ss2.sin_port = htons(back_up_port2);
                //  addr_ss2.sin_addr.s_addr = inet_addr(ip);
                //
                //

                time(&strt);
                while (connect(sock_ss, (struct sockaddr *)&addr_ss, sizeof(addr_ss)) < 0)
                {
                    time(&curr);
                    if (curr - strt > 7)
                    {
                        printf(RED "105: Could not connect to the Storage Server\n" reset);
                        close(sock_ss);
                        close(sock);
                        sock = socket(AF_INET, SOCK_STREAM, 0);
                        if (sock < 0)
                        {
                            perror(RED "101 : [-]Socket error" reset);
                            exit(1);
                        }
                        printf(BLU "[+]TCP server socket created.\n" reset);
                        memset(&addr, '\0', sizeof(addr));
                        addr.sin_family = AF_INET;
                        addr.sin_port = htons(NS_PORT);
                        addr.sin_addr.s_addr = inet_addr(IP_ADDRESS);
                        time(&strt);
                        while (connect(sock, (struct sockaddr *)&addr, sizeof(addr)) < 0)
                        {
                            time(&curr);
                            if (curr - strt > 7)
                            {
                                printf(REDHB "105: SERVER DISCONNECTED\n" reset);
                                exit(1);
                            }
                            perror(RED "101 : [-]Connection error" reset);
                            sleep(2);
                        }
                        continue;
                    }
                    perror(RED "102 : [-]Connection error" reset);
                    printf(BLU "Port: %d  Trying to connect again in 2 seconds.\n" reset, port);
                    sleep(2);
                }
                printf(BLU "Connected to the Storage Server.\n" reset);

                if (resp.CMD == 2)
                {
                    //  printf("The flag is %d\n",resp.FLAGS);
                    RESPONSE resp1;
                    req.done = 0;
                    printf(BLU "Request Package sent again to SS.\n" reset);
                    // req.write_port = RECV_ACK_PORT;
                    // printf("sending to ss %d\n",req.write_port);
                    send(sock_ss, (void *)&req, sizeof(req), 0);
                    if (req.FLAGS == 0)
                    {
                        // Create a structure to pass the request and saveptr to the thread
                        async_write_data *async_data = malloc(sizeof(async_write_data));
                        if (!async_data)
                        {
                            perror("Failed to allocate memory for async_write_data");
                            return;
                        }

                        // Initialize the async_write_data structure
                        // Copy the request struct
                        strcpy(async_data->saveptr, saveptr);
                        strcpy(async_data->path, req.path);
                        //  async_data->saveptr = saveptr; // Assign the saveptr (data to write)
                        async_data->sock_ss = sock_ss; // Assign the socket to be used for writing

                        // Create the thread for asynchronous write
                        pthread_t write_thread;
                        int ret = pthread_create(&write_thread, NULL, async_write_to_ss, (void *)async_data);
                        if (ret != 0)
                        {
                            perror("Failed to create thread for asynchronous write");
                            free(async_data); // Don't forget to free memory if thread creation fails
                            return;
                        }
                        // wait on condition variable here
                        sem_wait(&write_sem);
                        pthread_detach(write_thread);

                        printf("Asynchronous write started. Client will be notified upon completion.\n");
                        CLIENT_ACK *ack = (CLIENT_ACK *)malloc(sizeof(CLIENT_ACK));
                        ack->done = 1;
                        ack->Error_Code = 0;
                        if (send(sock, (void *)ack, sizeof(CLIENT_ACK), 0) != sizeof(CLIENT_ACK))
                        {
                            printf(REDHB "Server Disconnected\n" reset);
                            break;
                        }
                    }
                    else
                    {
                        // printf("yoyoyo\n");

                        int remaining = strlen(saveptr);
                        int offset = 0;

                        while (remaining > 0)
                        {

                            strcpy(req.Request_Data, saveptr + offset);
                            if (remaining < CHUNK_SIZE)
                            {
                                req.done = 1;
                                strcat(req.path, "\0");
                            }
                            else
                            {
                                req.done = 0;
                            }
                            int sent = send(sock_ss, (void *)&req, sizeof(req), 0);
                            sent = strlen(req.Request_Data);

                            remaining -= sent;
                            offset += sent;
                        }
                        recv(sock_ss, &resp1, sizeof(resp1), 0);
                        if (resp1.Error_Code != 0)
                        {
                            printf(RED "Error Code: %d\n" reset, resp1.Error_Code);
                            continue;
                        }
                        else
                        {
                            printf(BWHT "%s\n" reset, resp1.Response_Data);
                        }

                        CLIENT_ACK *ack = (CLIENT_ACK *)malloc(sizeof(CLIENT_ACK));
                        ack->done = 1;
                        ack->Error_Code = 0;
                        if (send(sock, (void *)ack, sizeof(CLIENT_ACK), 0) != sizeof(CLIENT_ACK))
                        {
                            printf(REDHB "Server Disconnected\n" reset);
                            break;
                        }
                    }
                }
                else
                {
                    printf(BLU "Request Package sent again to SS.\n" reset);
                    send(sock_ss, (void *)&req, sizeof(req), 0);
                }

                if (resp.CMD != 2)
                {
                    read_from_ss(sock_ss);
                    // char *finalString = NULL;
                    // size_t totalReceived = 0;
                    // size_t bufferSize = 0;
                    // RESPONSE *resp1;
                    // resp1 = (RESPONSE *)malloc(sizeof(RESPONSE));
                    // ssize_t tbr = 0;
                    // ssize_t bl = sizeof(RESPONSE);
                    // char *buffer = (char *)resp1;
                    //     while (bl>0) {
                    //         ssize_t br = recv(sock_ss, buffer + tbr, bl, 0);
                    //         if (br <= 0) {
                    //             perror("recv");
                    //             break;
                    //         }
                    //         tbr += br;
                    //         bl -= br;
                    //     }
                    //    printf("tbr sz: %d %d\n", tbr, sizeof(RESPONSE));
                    //    printf("data: %s\n", resp1->Response_Data);
                    // resp1 = (RESPONSE *)malloc(sizeof(RESPONSE));
                    // int curpack = 0;
                    // while (1)
                    // {
                    //     printf("pack no: %d\n", ++curpack);
                    //     ssize_t received;
                    //     r = recv(sock_ss, resp1, sizeof(RESPONSE), 0);
                    //     printf("%s\n", resp1->Storage_IP);
                    //     // char chunk[CHUNK_SIZE];
                    //     received = strlen(resp1->Response_Data);

                    //     //    printf("%d %s\n",received, resp1->Response_Data);

                    //     if (resp1->Error_Code != 0)
                    //     {
                    //         printf(RED "Error Code: %d\n" reset, resp1->Error_Code);
                    //         // continue;
                    //         break;
                    //     }
                    //     printf("%s", resp1->Response_Data);

                    //     //     memcpy(finalString + totalReceived, resp1->Response_Data, received);
                    //     //     totalReceived += received;
                    //     if (resp1->done == 1)
                    //     {
                    //         break;
                    //     }
                    // }

                    // }
                    // close(sock_ss);
                    // printf(BLU "Disconnected from the storage server.\n" reset);

                    CLIENT_ACK *ack = (CLIENT_ACK *)malloc(sizeof(CLIENT_ACK));
                    ack->done = 1;
                    ack->Error_Code = 0;
                    if (send(sock, (void *)ack, sizeof(CLIENT_ACK), 0) != sizeof(CLIENT_ACK))
                    {
                        printf(REDHB "Server Disconnected\n" reset);
                        break;
                    }
                }
            }
            else if (resp.CMD == 8)
            {
                printf("%s\n", resp.Response_Data);
                RESPONSE *resp1;
                while (1)
                {
                    resp1 = (RESPONSE *)malloc(sizeof(RESPONSE));
                    ssize_t received;

                    r = RECV(sock, resp1, sizeof(RESPONSE), 0);

                    received = r;
                    if (resp1->done == 1)
                    {
                        printf("hi\n");
                        break;
                    }
                    if (resp1->Error_Code != 0)
                    {
                        printf(RED "Error Code: %d\n" reset, resp1->Error_Code);
                        continue;
                    }
                    printf(BWHT "%s" reset, resp1->Response_Data);
                    free(resp1);
                }
            }
            else if (resp.CMD == 9)
            {
                // Connect to the Storage Server
                char *ip = resp.Storage_IP;
                int port = resp.Storage_Port;
                int sock_ss;
                struct sockaddr_in addr_ss;

                sock_ss = socket(AF_INET, SOCK_STREAM, 0);
                if (sock_ss < 0)
                {
                    perror("Socket creation failed");
                    return;
                }

                memset(&addr_ss, 0, sizeof(addr_ss));
                addr_ss.sin_family = AF_INET;
                addr_ss.sin_port = htons(port);
                addr_ss.sin_addr.s_addr = inet_addr(ip);

                if (connect(sock_ss, (struct sockaddr *)&addr_ss, sizeof(addr_ss)) < 0)
                {
                    perror("Failed to connect to the Storage Server");
                    close(sock_ss);
                    return;
                }

                printf("Connected to the Storage Server for live streaming.\n");
                send(sock_ss, (void *)&req, sizeof(req), 0);

                FILE *mpv_pipe = popen("mpv -", "w");
                if (!mpv_pipe)
                {
                    perror("Failed to open mpv pipe");
                    close(sock_ss);
                    return;
                }

                // Debug file to inspect binary data
                FILE *debug_file = fopen("debug_audio_output.bin", "wb");
                if (!debug_file)
                {
                    perror("Failed to open debug file");
                    pclose(mpv_pipe);
                    close(sock_ss);
                    return;
                }

                RESPONSE resp1;
                while (1)
                {
                    // Receive binary chunks from the storage server
                    int r = RECV(sock_ss, &resp1, sizeof(RESPONSE), 0);
                    if (r <= 0)
                    {
                        if (r == 0)
                            fprintf(stderr, "Server disconnected during streaming.\n");
                        else
                            perror("Streaming interrupted");

                        break;
                    }

                    // Calculate actual data size
                    int data_size = resp1.data_length;

                    // Write binary data to debug file
                    fwrite(resp1.Response_Data, 1, data_size, debug_file);

                    // Write binary audio data directly to mpv
                    fwrite(resp1.Response_Data, 1, data_size, mpv_pipe);

                    // Flush to ensure the buffer is processed immediately
                    fflush(mpv_pipe);

                    // Check if the server indicates the end of the stream
                    if (resp1.done == 1)
                    {
                        printf("Streaming completed.\n");
                        break;
                    }
                }

                fclose(debug_file);
                pclose(mpv_pipe);
                close(sock_ss);
                printf("Live music streaming completed.\n");

                CLIENT_ACK *ack = (CLIENT_ACK *)malloc(sizeof(CLIENT_ACK));
                ack->done = 1;
                ack->Error_Code = 0;
                if (send(sock, (void *)ack, sizeof(CLIENT_ACK), 0) != sizeof(CLIENT_ACK))
                {
                    printf(REDHB "Server Disconnected\n" reset);
                    break;
                }
            }

            else
            {
                if (resp.Error_Code != 0)
                {
                    printf(RED "Error Code : %d\n" reset, resp.Error_Code);
                }
                else
                    printf(BWHT "%s\n" reset, resp.Response_Data);
            }
        }
    }

    close(sock);
    printf(BLU "Disconnected from the server.\n" reset);

    return 0;
}