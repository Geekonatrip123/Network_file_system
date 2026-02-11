#include "nheaders.h"


//
// ░▒▓███████▓▒░ ░▒▓██████▓▒░▒▓████████▓▒░▒▓████████▓▒░░▒▓███████▓▒░ 
// ░▒▓█▓▒░░▒▓█▓▒░▒▓█▓▒░░▒▓█▓▒░ ░▒▓█▓▒░   ░▒▓█▓▒░      ░▒▓█▓▒░        
// ░▒▓█▓▒░░▒▓█▓▒░▒▓█▓▒░░▒▓█▓▒░ ░▒▓█▓▒░   ░▒▓█▓▒░      ░▒▓█▓▒░        
// ░▒▓█▓▒░░▒▓█▓▒░▒▓█▓▒░░▒▓█▓▒░ ░▒▓█▓▒░   ░▒▓██████▓▒░  ░▒▓██████▓▒░  
// ░▒▓█▓▒░░▒▓█▓▒░▒▓█▓▒░░▒▓█▓▒░ ░▒▓█▓▒░   ░▒▓█▓▒░             ░▒▓█▓▒░ 
// ░▒▓█▓▒░░▒▓█▓▒░▒▓█▓▒░░▒▓█▓▒░ ░▒▓█▓▒░   ░▒▓█▓▒░             ░▒▓█▓▒░ 
// ░▒▓█▓▒░░▒▓█▓▒░░▒▓██████▓▒░  ░▒▓█▓▒░   ░▒▓████████▓▒░▒▓███████▓▒░  
// 
//
// always get parent lock before child lock to avoid deadlock
// and other errors
//
// check deleted for all read write operations


tree * file_tree = NULL;

void wr_lock_node(tree * tnode)
{
    pthread_rwlock_wrlock(&(tnode->file_info->flock));
}

void rd_lock_node(tree * tnode)
{
    pthread_rwlock_rdlock(&(tnode->file_info->flock));
}

void unlock_node(tree * tnode)
{
    pthread_rwlock_unlock(&(tnode->file_info->flock));
}

void delete_file(tree * tnode)
{
    send_ss_delete(tnode->file_info->pname, tnode->file_info->ssid);
    send_ss_delete(tnode->file_info->pname, tnode->file_info->bssid_1);
    send_ss_delete(tnode->file_info->pname, tnode->file_info->bssid_2);
    tnode->file_info->deleted = 1;
    tnode->file_info->last_modified = time(NULL);
}

tree * create_node(char * pathname, int ft)
{
    f_info * fp = create_file(pathname, ft);
    if(!fp) return NULL;
    tree * tnode = (tree*)malloc(sizeof(tree));
    if(!tnode)
    {
        free(fp);
        return NULL;
    }
    tnode->nchild = 0;
    tnode->parent = NULL;
    tnode->next = NULL;
    tnode->prev = NULL;
    tnode->child = NULL;
    tnode->ftype = ft;
    tnode->file_info = fp;
    fp->node = tnode;
    int ret = pthread_rwlock_init(&(fp->flock), NULL);
    if(ret)
    {
        free(fp);
        free(tnode);
        return NULL;
    }
    return tnode;
}

int init_tree()
{
    if(file_tree) return 0;
    file_tree = create_node("/\0", 1);
    if(!file_tree) return 0;
    return 1;
}

tree * add_child(tree * dir, char * pathname, int ft)
{
    if(dir->ftype==0) return NULL;
    tree * new_child = create_node(pathname, ft);
    if(!new_child) return NULL;
    // pthread_rwlock_wrlock(&(dir->file_info->flock));
    // printf("here in ad1\n");
    wr_lock_node(dir);
    // printf("here in ad2\n");
    new_child->parent = dir;
    if(dir->child==NULL)
    {
        dir->child = new_child;
        // pthread_rwlock_unlock(&(dir->file_info->flock));
        unlock_node(dir);
        return new_child;
    }
    // note to always get parent lock before child lock to avoid deadlock
    // and other errors
    // pthread_rwlock_wrlock(&(dir->child->file_info->flock));
    wr_lock_node(dir->child);
    new_child->next = dir->child;
    dir->child->prev = new_child;
    // pthread_rwlock_unlock(&(dir->child->file_info->flock));
    unlock_node(dir->child);
    dir->child = new_child;
    // pthread_rwlock_unlock(&(dir->file_info->flock));
    unlock_node(dir);
    return new_child;
}

void wr_lock_dfs(tree * tnode)
{
    wr_lock_node(tnode);
    if(tnode->child)
    {
        wr_lock_dfs(tnode->child);
    }
    if(tnode->next)
    {
        wr_lock_dfs(tnode->next);
    }
}

void del_dfs(tree * tnode)
{
    if(tnode->child)
    {
        del_dfs(tnode->child);
    }
    delete_file(tnode);
    if(tnode->next)
    {
        del_dfs(tnode->next);
    }
}

void unlock_dfs(tree * tnode)
{
    if(tnode->child)
    {
        unlock_dfs(tnode->child);
    }
    if(tnode->next)
    {
        unlock_dfs(tnode->next);
    }
    unlock_node(tnode);
}

int delete_node(tree * tnode)
{
    printf("on node %s\n", tnode->file_info->pname);
    if(!tnode->parent) return 0;
    if(tnode->file_info->deleted) return 0;
    // pthread_rwlock_wrlock(&(tnode->parent->file_info->flock));
    // wr_lock_node(tnode->parent);
    wr_lock_node(tnode);
    if(tnode->child)
    {
        wr_lock_dfs(tnode->child);
    }
    if(tnode->child)
    {
        del_dfs(tnode->child);
    }
    delete_file(tnode);
    if(tnode->child)
    {
        unlock_dfs(tnode->child);
    }
    unlock_node(tnode);
    return 1;
}

int first_diff(char * s, char * t)
{
    int x = strlen(s);
    int y = strlen(t);
    int z = (x < y ? x : y);

    for(int i=0; i<z; i++)
    {
        if(s[i]==t[i]) continue;
        return i;
    }
    return z;
}

f_info * get_from_tree(char * name, tree * dir)
{
    if(strcmp(name, dir->file_info->pname)==0) return dir->file_info;
    if(!dir->child) return NULL;
    rd_lock_node(dir);
    tree * cc = dir->child;
    while(cc)
    {
        if(first_diff(name, cc->file_info->pname)>=strlen(cc->file_info->pname))
        {
            unlock_node(dir);
            return get_from_tree(name, cc);
        }
        cc = cc->next;
    }
    unlock_node(dir);
    return NULL;
}

void rd_lock_dfs(tree * tnode)
{
    rd_lock_node(tnode);
    if(tnode->child)
    {
        rd_lock_dfs(tnode->child);
    }
    if(tnode->next)
    {
        rd_lock_dfs(tnode->next);
    }
}

int list_dfs(tree * tnode, int sock, int dp, int st)
{
    RESPONSE response;
    response.CMD = LIST;
    response.Error_Code = 0;
    response.done = 0;
    for(int i=0; i<dp-1; i++)
    {
        response.Response_Data[i] = ' ';
    }
    if(dp) response.Response_Data[dp-1] = '|';
    response.Response_Data[dp] = '-';
    if(tnode->ftype==0)
    {
        snprintf(&(response.Response_Data[dp+1]), sizeof(response.Response_Data) - (dp+1), GRN "%s\n"  RESET_COLOR "\0", &(tnode->file_info->pname[st]));
    }
    else
    {
        snprintf(&(response.Response_Data[dp+1]), sizeof(response.Response_Data) - (dp+1), BLU "%s\n"  RESET_COLOR "\0", &(tnode->file_info->pname[st]));
    }
    int ret = 1;
    if(!tnode->file_info->deleted) ret = send(sock, &response, sizeof(response), 0);
    if(ret<=0)
    {
        RESPONSE resp2;
        resp2.Error_Code = 1;
        send(sock, &resp2, sizeof(resp2), 0);
        return 0;
    }
    if(tnode->child && tnode->file_info->deleted!=1)
    {
        int nst = 0;
        if(st==0) nst = 1;
        else nst = strlen(tnode->file_info->pname)+1;
        ret = list_dfs(tnode->child, sock, dp+1, nst);
        if(!ret)
        {
            return 0;
        }
    }
    if(tnode->next && dp)
    {
        ret = list_dfs(tnode->next, sock, dp, st);
        if(!ret) return 0;
    }
    return 1;
}

int list_dfs_dbg(tree * tnode, int sock, int dp, int st)
{
    // RESPONSE response;
    // response.CMD = LIST;
    // response.Error_Code = 0;
    // response.done = 0;
    // printf("here in list in %s\n", tnode->file_info->pname);
    char tbp[MAX_BUFFER];
    for(int i=0; i<dp-1; i++)
    {
        tbp[i] = ' ';
    }
    if(dp) tbp[dp-1] = '|';
    tbp[dp] = '-';
    if(tnode->ftype==0)
    {
        snprintf(&(tbp[dp+1]), sizeof(tbp) - (dp+1), GRN "%s\n"  RESET_COLOR "\0", &(tnode->file_info->pname[st]));
    }
    else
    {
        snprintf(&(tbp[dp+1]), sizeof(tbp) - (dp+1), BLU "%s\n"  RESET_COLOR "\0", &(tnode->file_info->pname[st]));
    }
    int ret = 1;
    // if(!tnode->file_info->deleted) ret = send(sock, &response, sizeof(response), 0);
    if(!tnode->file_info->deleted) printf("%s", tbp);
    if(ret<=0)
    {
        RESPONSE resp2;
        resp2.Error_Code = 1;
        send(sock, &resp2, sizeof(resp2), 0);
        return 0;
    }
    // printf("childe ptr : %p\n", tnode->child);
    if(tnode->child && tnode->file_info->deleted!=1)
    {
        // printf("reahed here in %s\n", tnode->child->file_info->pname);
        int nst = 0;
        if(st==0) nst = 1;
        else nst = strlen(tnode->file_info->pname)+1;
        // printf("here too\n");
        ret = list_dfs_dbg(tnode->child, sock, dp+1, nst);
        if(!ret)
        {
            return 0;
        }
    }
    if(tnode->next)
    {
        ret = list_dfs_dbg(tnode->next, sock, dp, st);
        if(!ret) return 0;
    }
    return 1;
}

void list_dir(tree * tnode, int sock)
{
    rd_lock_dfs(tnode);
    int i = 0;
    if(strcmp("/", tnode->file_info->pname)==0) i = 0;
    else
    {
        for(int j = 0; j<strlen(tnode->file_info->pname); j++)
        {
            if(tnode->file_info->pname[j]=='/') i = j+1;
        }
    }
    int ret = list_dfs(tnode, sock, 0, i);
    if(!ret)
    {
        unlock_dfs(tnode);
        return;
    }
    RESPONSE response;
    response.CMD = LIST;
    response.Error_Code = 0;
    response.done = 1;
    send(sock, &response, sizeof(response), 0);
    unlock_dfs(tnode);
}

void backup_dfs(tree * tnode) {
//  tree * tnode = file_tree;
    printf("at %s\n", tnode->file_info->pname);
    if (tnode->file_info->deleted == 0 && tnode->file_info->ftype == 0) {
        if (tnode->file_info->last_modified > tnode->file_info->last_backup) {
            if (tnode->file_info->bssid_1 == -1) {
                tnode->file_info->bssid_1 = allocate_backup_ss_1(tnode->file_info->ssid);
            }
            if (tnode->file_info->bssid_2 == -1) {
                tnode->file_info->bssid_2 = allocate_backup_ss_2(tnode->file_info->ssid, tnode->file_info->bssid_1);
            }
            printf("backing up %s to server %d and %d\n", tnode->file_info->pname, tnode->file_info->bssid_1, tnode->file_info->bssid_2);
            send_ss_create(tnode->file_info->pname, tnode->file_info->bssid_1, 0);
            send_ss_create(tnode->file_info->pname, tnode->file_info->bssid_2, 0);
            send_ss_inter(tnode->file_info->pname, tnode->file_info->pname, tnode->file_info->ssid, tnode->file_info->bssid_1);
            send_ss_inter(tnode->file_info->pname, tnode->file_info->pname, tnode->file_info->ssid, tnode->file_info->bssid_2);
            tnode->file_info->last_backup = time(NULL);
        }
    }
    if(tnode->child)
    {
        backup_dfs(tnode->child);
    }
    if(tnode->next)
    {
        backup_dfs(tnode->next);
    }
}

void a_backup_dfs() {
    tree * tnode = file_tree;
    rd_lock_dfs(tnode);
    backup_dfs(tnode);
    unlock_dfs(file_tree);
}

int add_path(char * path, int ft)
{
    printf("Called add_path with path=%s, ft=%d\n", path, ft);
    if(!is_valid_pathname(path))
    {
        return 0;
    }
    f_info * exts = get_file_pointer(path);
    if(exts) return 1;
    tree * tnode = file_tree;
    tnode->file_info->deleted = 0;
    char new_path[MAX_LEN+5];
    memset(new_path, 0, MAX_LEN+5);
    for(int i=1; i<=strlen(path); i++)
    {
        printf("dn i=%d\n", i);
        if(path[i]=='/' || path[i]=='\0')
        {
            printf("dbg %s i:%d\n",path, i);
            strncpy(new_path, path, i);
            f_info * fp = get_file_pointer(new_path);
            if(!fp)
            {
                int nft = 0;
                if(strlen(new_path)==strlen(path)) nft = ft;
                else
                {
                    nft = 1;
                }
                printf("here with new_path=%s, nft=%d, tnode=%s\n", new_path, nft, tnode->file_info->pname);
                tnode = add_child(tnode, new_path, nft);
                if(!tnode)
                {
                    return 0;
                }
                if(strlen(new_path)==strlen(path)) return 1;
            }
            else
            {
                if(strlen(new_path)==strlen(path)) return 1;
                if(fp->ftype==0) return 0;
                tnode = fp->node;
            }
        }
    }
    return 1;
}

int copy_dfs(tree * tnode, char * path1, char * path2)
{
    if(tnode->file_info->deleted)
    {
        printf("deleted tnode %s\n", tnode->file_info->pname);
        int ret = 1;
        if(tnode->next)
        {
            ret = copy_dfs(tnode->next, path1, path2);
        }
        return ret;
    }
    char np1[MAX_LEN+5];
    char np2[MAX_LEN+5];
    memset(np1, 0, sizeof(np1));
    memset(np2, 0, sizeof(np2));
    strcpy(np1, tnode->file_info->pname);
    strcpy(np2, path2);
    strcat(np2, &(tnode->file_info->pname[strlen(path1)]));
    int rv = create_file_ss(np2, tnode->ftype);
    if(!rv) return 0;
    int ret = 1;
    f_info * fp1 = get_file_pointer(np1);
    f_info * fp2 = get_file_pointer(np2);
    if(fp1==NULL || fp2==NULL)
    {
        return 0;
    }
    // copy from np1 to np2 if ftype==0
    if(fp1->ftype==0) ret &= send_ss_inter(np1, np2, fp1->ssid, fp2->ssid);
    if(!ret) return 0;
    if(tnode->child)
    {
        ret &= copy_dfs(tnode->child, path1, path2);
        if(!ret) return 0;
    }
    if(tnode->next)
    {
        ret &= copy_dfs(tnode->next, path1, path2);
    }
    return ret;
}

int copy_nodes(tree * node1, tree * node2)
{
    rd_lock_dfs(node1);
    int ret = 1;
    if(node1->child)
    {
        ret = copy_dfs(node1->child, node1->file_info->pname, node2->file_info->pname);
    }
    unlock_dfs(node1);
    return ret;
}
