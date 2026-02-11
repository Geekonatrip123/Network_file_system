#include "nheaders.h"

extern int num_storage_servers;

int check_valid_and_nr(char * path)
{
    if(!is_valid_pathname(path)) return 0;
    if(strcmp(path, "/")==0) return 0;
    return 1;
}

void handle_read(int sock, char *path, int cmd_type) {
    printf("Got read request for %s\n", path);
    

    RESPONSE response;
    response.CMD = cmd_type;
    
    /*response.Error_Code = 0;
    response.done = 1;
    strcpy(response.Storage_IP, storage_servers[0].ip);
    response.Storage_Port = storage_servers[0].c_port;
    printf("IP: %s, Port: %d\n", response.Storage_IP, response.Storage_Port);
    response.exists[0] = 0, response.exists[1] = 0;
    write(sock, &response, sizeof(response));
    return;*/



    if (!check_valid_and_nr(path)) {
        response.Error_Code = 1;
        send(sock, &response, sizeof(response), 0);
        return;
    }
    printf("path: %s\n", path);
    f_info * file = get_file_pointer(path);
    if (file) printf("file ss id ss ip ss port : %d %s %d\n", file->ssid, storage_servers[file->ssid].ip, storage_servers[file->ssid].c_port);
    if(file==NULL)
    {
        response.Error_Code = OPFAIL;
        send(sock, &response, sizeof(response), 0);
        return;
    }
    pthread_rwlock_rdlock(&file->flock);
    if (file == NULL || file->deleted || file->ftype == 1) { // file does not exist or is a directory
        response.Error_Code = 1;
        send(sock, &response, sizeof(response), 0);
        pthread_rwlock_unlock(&file->flock);
        return;
    }
    strcpy(response.Storage_IP, storage_servers[file->ssid].ip);
    response.Storage_Port = storage_servers[file->ssid].c_port;
    if (file->bssid_1 != -1) {
        strcpy(response.BSS1_IP, storage_servers[file->bssid_1].ip);
        response.BSS1_Port = storage_servers[file->bssid_1].c_port;
        response.exists[0] = 1;
    } else {
        response.exists[0] = 0;
    }
    if (file->bssid_2 != -1) {
        strcpy(response.BSS2_IP, storage_servers[file->bssid_2].ip);
        response.BSS2_Port = storage_servers[file->bssid_2].c_port;
        response.exists[1] = 1;
    } else {
        response.exists[1] = 0;
    }
    response.done = 1;
    response.Error_Code = OPDONE;
    if (!storage_servers[file->ssid].in_use) {
        if (file->bssid_1 != -1 && !storage_servers[file->bssid_1].in_use) {
            if (file->bssid_2 != -1 && !storage_servers[file->bssid_2].in_use) {
                response.Error_Code = OPFAIL;
            } else {
                strcpy(response.Storage_IP, storage_servers[file->bssid_2].ip);
                response.Storage_Port = storage_servers[file->bssid_2].c_port;
            }
        } else {
            strcpy(response.Storage_IP, storage_servers[file->bssid_1].ip);
            response.Storage_Port = storage_servers[file->bssid_1].c_port;
        }
    }
    printf("IP: %s, Port: %d\n", response.Storage_IP, response.Storage_Port);
    write(sock, &response, sizeof(response));
    // RECV(sock, &response, sizeof(response), 0); // get ack from client that reading is done
    CLIENT_ACK ack;
    RECV(sock, &ack, sizeof(ack), 0);
    pthread_rwlock_unlock(&file->flock);
}

void handle_write(int sock, char *path) {
    printf("Received write request for %s\n", path);
    RESPONSE response;
    response.CMD = WRITE;
    /*
    response.Error_Code = 0;
    response.done = 1;
    strcpy(response.Storage_IP, storage_servers[0].ip);
    response.Storage_Port = storage_servers[0].c_port;
    printf("IP: %s, Port: %d\n", response.Storage_IP, response.Storage_Port);
    response.exists[0] = 0, response.exists[1] = 0;
    write(sock, &response, sizeof(response));
    return;
    */
    if (!check_valid_and_nr(path)) {
        response.Error_Code = 1;
        send(sock, &response, sizeof(response), 0);
        return;
    }
    f_info * file = get_file_pointer(path);
    if(!file)
    {
        response.Error_Code = 1;
        send(sock, &response, sizeof(response), 0);
        return;
    }
    pthread_rwlock_wrlock(&file->flock);
    if (file == NULL || file->deleted || file->ftype == 1) { // file does not exist or is a directory
        response.Error_Code = 1;
        write(sock, &response, sizeof(response));
        pthread_rwlock_unlock(&file->flock);
        return;
    }
    printf("Passed checks, can write to file.\n");
    strcpy(response.Storage_IP, storage_servers[file->ssid].ip);
    response.Storage_Port = storage_servers[file->ssid].c_port;
    if (file->bssid_1 != -1) {
        strcpy(response.BSS1_IP, storage_servers[file->bssid_1].ip);
        response.BSS1_Port = storage_servers[file->bssid_1].c_port;
        response.exists[0] = 1;
    } else {
        response.exists[0] = 0;
    }
    if (file->bssid_2 != -1) {
        strcpy(response.BSS2_IP, storage_servers[file->bssid_2].ip);
        response.BSS2_Port = storage_servers[file->bssid_2].c_port;
        response.exists[1] = 1;
    } else {
        response.exists[1] = 0;
    }
    response.done = 1;
    response.Error_Code = 0;
    printf("Sending response back to client about server");
    printf("ip port: %s %d\n", response.Storage_IP, response.Storage_Port);
    write(sock, &response, sizeof(response));
    // RECV(sock, &response, sizeof(ClientRequest), 0); // get ack from client that writing is done
    CLIENT_ACK ack;
    RECV(sock, &ack, sizeof(ack), 0);
    file->last_modified = time(NULL);
    pthread_rwlock_unlock(&file->flock);
}

int generate_random_number(int min, int max) {
    return min + (rand() % (max - min + 1));
}

int allocate_ss()
{
    int x = num_storage_servers;
    if(x<1) return 0;
    int p = generate_random_number(0, x-1);
    while (!storage_servers[p].in_use)
        p = generate_random_number(0, x-1);
    return p;
}

int allocate_backup_ss_1(int ss)
{
    int x, p;
    x = num_storage_servers;
    printf("x: %d\n", x);
    if(x<3) return -1;
    p=generate_random_number(0, x-1);
    while(p==ss || !storage_servers[p].in_use)
    {
        p=generate_random_number(0, x-1);
    }
    return p;
}

int allocate_backup_ss_2(int ss, int bss)
{
    int x = num_storage_servers;
    if(bss==-1) return -1;
    if(x<3) return -1;
    int p=generate_random_number(0, x-1);
    while(p==ss || p==bss || !storage_servers[p].in_use)
    {
        p=generate_random_number(0, x-1);
    }
    return p;
}

void handle_create(int sock, char * path, int ftype)
{
    RESPONSE response;
    response.CMD = CREATE;
    // if(!is_valid_pathname(path))
    // {
    //     response.Error_Code = 1;
    //     write(sock, &response, sizeof(response));
    //     return;
    // }
    // if(strcmp("/", path)==0)
    // {
    //     response.Error_Code = 1;
    //     write(sock, &response, sizeof(response));
    //     return;
    // }
    if(!check_valid_and_nr(path))
    {
        response.Error_Code = 1;
        write(sock, &response, sizeof(response));
        return;
    }
    f_info * exst = get_file_pointer(path);
    int x = strlen(path);
    int i;
    for(i=x-1; i>=0; i--)
    {
        if(path[i]=='/') break;
    }
    int fs = -1;
    if(i==0) fs = 1;
    else fs = i;
    char dir_path[MAX_LEN+5];
    memset(dir_path, 0, MAX_LEN+5);
    strncpy(dir_path, path, fs);
    f_info * dir_f = get_file_pointer(dir_path);
    if(!dir_f)
    {
        response.Error_Code = 1;
        write(sock, &response, sizeof(response));
        return;
    }
    if(dir_f->deleted)
    {
        response.Error_Code = 1;
        write(sock, &response, sizeof(response));
        return;
    }
    if(exst && exst->deleted==0)
    {
        response.Error_Code = 1;
        write(sock, &response, sizeof(response));
        return;
    }
    else if(exst)
    {
        int x1 = send_ss_create(path, exst->ssid, ftype);
        int x2 = send_ss_create(path, exst->bssid_1, ftype);
        int x3 = send_ss_create(path, exst->bssid_2, ftype);
        if(x1 && x2 && x3)
        {
            exst->ftype = ftype;
            exst->node->ftype = ftype;
            if(exst->ftype==0) exst->node->child = 0;
            exst->deleted = 0;
        }
        else
        {
            response.Error_Code = 1;
            write(sock, &response, sizeof(response));
            return;
        }
        response.Error_Code = 0;
        response.done = 1;
        memset(response.Response_Data, 0, MAX_BUFFER);
        snprintf(response.Response_Data, MAX_BUFFER, "File Created Successfully!\n\0");
        write(sock, &response, sizeof(response));
        return;
    }
    int ss = allocate_ss();
    int bs_1 = -1;
    int bs_2 = -1;
    if(!ftype) bs_1 = allocate_backup_ss_1(ss);
    if(!ftype) bs_2 = allocate_backup_ss_2(ss, bs_1);
    printf("ss bs1 bs2: %d %d %d\n", ss, bs_1, bs_2);
    int x1 = send_ss_create(path, ss, ftype);
    int x2 = send_ss_create(path, bs_1, ftype);
    int x3 = send_ss_create(path, bs_2, ftype);
    if(x1 && x2 && x3)
    {
        tree * dir_ft = dir_f->node;
        add_child(dir_ft, path, ftype);
        f_info * fp_new = get_file_pointer(path);
        fp_new->ssid = ss;
        fp_new->bssid_1 = bs_1;
        fp_new->bssid_2 = bs_2;
    }
    else
    {
        response.Error_Code = 1;
        write(sock, &response, sizeof(response));
        return;
    }
    response.Error_Code = 0;
    memset(response.Response_Data, 0, MAX_BUFFER);
    snprintf(response.Response_Data, MAX_BUFFER, "File Created Successfully!\n\0");
    write(sock, &response, sizeof(response));
    return;
}

int create_file_ss(char * path, int ftype)
{
    RESPONSE response;
    response.CMD = CREATE;
    // if(!is_valid_pathname(path))
    // {
    //     response.Error_Code = 1;
    //     write(sock, &response, sizeof(response));
    //     return;
    // }
    // if(strcmp("/", path)==0)
    // {
    //     response.Error_Code = 1;
    //     write(sock, &response, sizeof(response));
    //     return;
    // }
    if(!check_valid_and_nr(path))
    {
        response.Error_Code = 1;
        // write(sock, &response, sizeof(response));
        return 0;
    }
    f_info * exst = get_file_pointer(path);
    int x = strlen(path);
    int i;
    for(i=x-1; i>=0; i--)
    {
        if(path[i]=='/') break;
    }
    int fs = -1;
    if(i==0) fs = 1;
    else fs = i;
    char dir_path[MAX_LEN+5];
    memset(dir_path, 0, MAX_LEN+5);
    strncpy(dir_path, path, fs);
    f_info * dir_f = get_file_pointer(dir_path);
    if(!dir_f)
    {
        response.Error_Code = 1;
        // write(sock, &response, sizeof(response));
        return 0;
    }
    if(dir_f->deleted)
    {
        response.Error_Code = 1;
        // write(sock, &response, sizeof(response));
        return 0;
    }
    if(exst && exst->deleted==0)
    {
        if(exst->ftype!=ftype)
        {
            return 0;
        }
        response.Error_Code = 1;
        // write(sock, &response, sizeof(response));
        return 1;
    }
    else if(exst)
    {
        int x1 = send_ss_create(path, exst->ssid, ftype);
        int x2 = send_ss_create(path, exst->bssid_1, ftype);
        int x3 = send_ss_create(path, exst->bssid_2, ftype);
        if(x1 && x2 && x3)
        {
            exst->ftype = ftype;
            exst->node->ftype = ftype;
            if(exst->ftype==0) exst->node->child = NULL;
            exst->deleted = 0;
        }
        else
        {
            response.Error_Code = 1;
            // write(sock, &response, sizeof(response));
            return 0;
        }
        response.Error_Code = 0;
        response.done = 1;
        memset(response.Response_Data, 0, MAX_BUFFER);
        snprintf(response.Response_Data, MAX_BUFFER, "File Created Successfully!\n\0");
        // write(sock, &response, sizeof(response));
        return 1;
    }
    int ss = allocate_ss();
    int bs_1 = -1;
    int bs_2 = -1;
    if(!ftype) bs_1 = allocate_backup_ss_1(ss);
    if(!ftype) bs_2 = allocate_backup_ss_2(ss, bs_1);
    printf("ss bs1 bs2: %d %d %d\n", ss, bs_1, bs_2);
    int x1 = send_ss_create(path, ss, ftype);
    int x2 = send_ss_create(path, bs_1, ftype);
    int x3 = send_ss_create(path, bs_2, ftype);
    if(x1 && x2 && x3)
    {
        tree * dir_ft = dir_f->node;
        add_child(dir_ft, path, ftype);
        f_info * fp_new = get_file_pointer(path);
        fp_new->ssid = ss;
        fp_new->bssid_1 = bs_1;
        fp_new->bssid_2 = bs_2;
    }
    else
    {
        response.Error_Code = 1;
        // write(sock, &response, sizeof(response));
        return 0;
    }
    response.Error_Code = 0;
    memset(response.Response_Data, 0, MAX_BUFFER);
    snprintf(response.Response_Data, MAX_BUFFER, "File Created Successfully!\n\0");
    // write(sock, &response, sizeof(response));
    return 1;
}

void handle_delete(int sock, char * path)
{
    RESPONSE response;
    if(!is_valid_pathname(path))
    {
        response.done = OPFAIL;
        write(sock, &response, sizeof(RESPONSE));
        return;
    }
    if(strcmp("/", path)==0)
    {
        response.done = OPFAIL;
        write(sock, &response, sizeof(RESPONSE));
        return;
    }
    f_info * fp = get_file_pointer(path);
    if(!fp)
    {
        response.done = OPFAIL;
        write(sock, &response, sizeof(RESPONSE));
        return;
    }
    int ret = delete_node(fp->node);
    if(!ret)
    {
        response.Error_Code = 1;
        write(sock, &response, sizeof(response));
        return;
    }
    response.Error_Code = 0;
    snprintf(response.Response_Data, MAX_BUFFER, "Deleted Successfully\n\0");
    write(sock, &response, sizeof(response));
    return;
}

void handle_list(int sock, char * path)
{
    RESPONSE response;
    response.CMD = LIST;
    if(!is_valid_pathname(path))
    {
        response.Error_Code = 1;
        write(sock, &response, sizeof(response));
        return;
    }
    f_info * fp = get_file_pointer(path);
    if(!fp)
    {
        response.Error_Code = 1;
        write(sock, &response, sizeof(response));
        return;
    }
    if(fp->deleted || fp->ftype==0)
    {
        response.Error_Code = 1;
        write(sock, &response, sizeof(response));
        return;   
    }
    response.Error_Code = 0;
    snprintf(response.Response_Data, MAX_BUFFER, "Listing directory\n");
    send(sock, &response, sizeof(response), 0);
    tree * tnode = fp->node;
    list_dir(tnode, sock);

}

void handle_copy(int sock, char * path1, char * path2)
{
    RESPONSE response;
    response.CMD = COPY;
    if(!is_valid_pathname(path1) || !is_valid_pathname(path2))
    {
        response.Error_Code = 1;
        write(sock, &response, sizeof(response));
        return;
    }
    if(!check_valid_and_nr(path2))
    {
        response.Error_Code = 1;
        write(sock, &response, sizeof(response));
        return;
    }
    if(first_diff(path1, path2)>=strlen(path1))
    {
        response.Error_Code = 1;
        write(sock, &response, sizeof(response));
        return;
    }
    f_info * fp1 = get_file_pointer(path1);
    if(!fp1)
    {
        response.Error_Code = 1;
        write(sock, &response, sizeof(response));
        return;
    }
    if(fp1->deleted)
    {
        response.Error_Code = 1;
        write(sock, &response, sizeof(response));
        return;
    }
    if(fp1->ftype==0)
    {
        int rv = create_file_ss(path2, 0);
        if(!rv)
        {
            response.Error_Code = 1;
            write(sock, &response, sizeof(response));
            return;
        }
        f_info * fp2 = get_file_pointer(path2);
        if(!fp2)
        {
            response.Error_Code = 1;
            write(sock, &response, sizeof(response));
            return;
        }
        pthread_rwlock_rdlock(&(fp1->flock));
        // copy from path1 to path2
        int cps = send_ss_inter(path1, path2, fp1->ssid, fp2->ssid);
        if(!cps)
        {
            response.Error_Code = 1;
            write(sock, &response, sizeof(response));
            return;
        }
        response.Error_Code = 0;
        response.done = 1;
        memset(response.Response_Data, 0, sizeof(response.Response_Data));
        snprintf(response.Response_Data, sizeof(response.Response_Data), "File copied successfully.\n");
        printf("sending file response to client\n");
        write(sock, &response, sizeof(response));
        pthread_rwlock_unlock(&(fp1->flock));
        return;
    }
    printf("here in dir stuff\n");
    f_info * fp2 = get_file_pointer(path2);
    if(fp2) delete_node(fp2->node);
    int rv2 = create_file_ss(path2, 1);
    if(!rv2)
    {
        response.Error_Code = 1;
        write(sock, &response, sizeof(response));
        return;
    }
    fp2 = get_file_pointer(path2);
    int ret = copy_nodes(fp1->node, fp2->node);
    if(!ret)
    {
        response.Error_Code = 2;
        write(sock, &response, sizeof(response));
        return;
    }
    response.Error_Code = 0;
    response.done = 1;
    memset(response.Response_Data, 0, sizeof(response.Response_Data));
    snprintf(response.Response_Data, sizeof(response.Response_Data), "File copied successfully.\n");
    printf("sending response to client\n");
    write(sock, &response, sizeof(response));
    return;
}
