#include <stdio.h>
#include <stdlib.h>
#include "nheaders.h"

void print_ip() {
    char ip_str[INET_ADDRSTRLEN];
    // Get the primary IP address by iterating over interfaces
    struct ifaddrs *ifaddr, *ifa;
    if (getifaddrs(&ifaddr) == -1) {
        perror("getifaddrs failed");
        exit(EXIT_FAILURE);
    }

    // Loop through linked list of interfaces to find a non-loopback IPv4 address
    for (ifa = ifaddr; ifa != NULL; ifa = ifa->ifa_next) {
        if (ifa->ifa_addr == NULL)
            continue;

        // Check if it is an IPv4 address
        if (ifa->ifa_addr->sa_family == AF_INET) {
            struct sockaddr_in *in_addr = (struct sockaddr_in *)ifa->ifa_addr;
            inet_ntop(AF_INET, &in_addr->sin_addr, ip_str, INET_ADDRSTRLEN);

            // Skip loopback address (127.0.0.1)
            if (strcmp(ip_str, "127.0.0.1") != 0) {
                printf("Server listening on IP: %s\n", ip_str);
                break;  // Print the first valid non-loopback IP and break out
            }
        }
    }

    freeifaddrs(ifaddr);  // Free the interface linked list
}

int main()
{
    srand(time(NULL));
    while(!init_tree())
    {
        printf("couldn't initialize file tree\n");
    }
    printf("initialized file tree\n");
    print_ip();
    //initialize ss
    pthread_t storage_init;
    pthread_create(&storage_init, NULL, storage_listener, NULL);
    pthread_create(&backup_thread, NULL, backup_handler, NULL);

    for (int i = 0; i < MIN_STORAGE_SERVERS; ++i) {
        printf("Waiting for storage server %d\n", i);
        pthread_mutex_lock(&storage_lock);
        while (num_storage_servers < MIN_STORAGE_SERVERS)
            pthread_cond_wait(&storage_cond, &storage_lock);
        pthread_mutex_unlock(&storage_lock);
    }

    //initialize cs
    pthread_t client_init;
    pthread_create(&client_init, NULL, client_listener, NULL);

    pthread_join(client_init, NULL);
    pthread_join(backup_thread, NULL);
    pthread_join(storage_init, NULL);
    // add_path("/hello", 0);
    // add_path("/dir1/1.c", 0);
    // f_info * fp = get_file_pointer("/dir1/1.c");
    // printf("ptr: %p\n", fp);
    // add_path("/dir1/dir2", 1);
    // add_path("/wehre/why", 1);
    // add_path("/where/why/who", 0);
    // fp = get_file_pointer("/");
    // printf("fp here: (%p)\n", fp);
    // list_dfs_dbg(fp->node, 0, 0, 0);
    return 0;
}
