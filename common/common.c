#include "headers.h"

int send_file(int sock, char * path)
{
    FILE *file = fopen(path, "rb");
    if (file == NULL) {
        perror("File open failed");
        return -1;
    }

    FileTrans packt;
    packt.done = 0;
    size_t bytes_read;

    while ((bytes_read = fread(packt.data, 1, sizeof(packt.data), file)) > 0) {
        packt.data_len = bytes_read;
        if (send(sock, &packt, sizeof(packt), 0) < 0) {
            perror("Send failed");
            fclose(file);
            return -1;
        }
    }

    packt.done = 1;
    send(sock, &packt, sizeof(packt), 0);

    fclose(file);
    return 1;
}

int recv_file(int sock, char * path)
{
    FILE *file = fopen(path, "wb");
    if (file == NULL) {
        perror("File open failed");
        return -1;
    }

    FileTrans packt;
    ssize_t bytes_received;

    while ((bytes_received = RECV(sock, &packt, sizeof(packt), 0)) > 0) {
        if(packt.done==1)
        {
            fclose(file);
            return 1;
        }
        if (fwrite(packt.data, 1, packt.data_len, file) < packt.data_len) {
            perror("File write failed");
            fclose(file);
            return -1;
        }
    }

    if (bytes_received < 0) {
        perror("Receive failed");
        fclose(file);
        FILE * file = fopen(path, "w");
        if (file == NULL) 
        {
            perror("File open failed");
            return -1;
        }
        fclose(file);
        return -1;
    }

    fclose(file);
    return 0;
}

int is_valid_filename(const char *filename, size_t length) {
    if(length<1) return 0;
    if (filename[0] == '-') {
        return 0;
    }

    for (size_t i = 0; i < length; i++) {
        char c = filename[i];
        if (!(isalnum(c) || c == '-' || c == '.' || c == '_')) {
            return 0;
        }
    }
    return 1;
}

int is_valid_pathname(const char *pathname) {
    // Check if the pathname is NULL or empty
    if (pathname == NULL || pathname[0] == '\0') {
        return 0;
    }
    if(pathname[0]!='/') return 0;

    // Check if the pathname length exceeds PATH_MAX
    if (strlen(pathname) > MAX_LEN) {
        return 0;
    }

    if(strcmp(pathname, "/")==0) return 1;

    // Check each component of the pathname
    const char *start = pathname+1;
    const char *ptr = pathname+1;
    while (*ptr) {
        if (*ptr == '/') {
            size_t component_length = ptr - start;
            if (!is_valid_filename(start, component_length)) {
                return 0;
            }
            start = ptr + 1;  // Move to the next component
        }
        ptr++;
    }

    int x = strlen(pathname);
    if(pathname[x-1]=='/') return 0;

    // Check the last component length (if pathname does not end with '/')
    size_t component_length = ptr - start;
    if (!is_valid_filename(start, component_length)) {
        return 0;
    }

    return 1;
}

int RECV(int sock, void *str, ssize_t size, int flg) {
    ssize_t bytes_received = 0;
    char *buffer = (char *)str;
    while (bytes_received < size) {
        ssize_t ret = recv(sock, buffer + bytes_received, size - bytes_received, flg);
        if (ret <= 0) return ret;
        if (ret < 0) {
            perror("Receive failed");
            return -1;
        }
        bytes_received += ret;
        if (ret == 0) {
            return bytes_received;
        }
    }
    return bytes_received;
}
