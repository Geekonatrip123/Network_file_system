#include "nheaders.h"

// int is_valid_filename(const char *filename, size_t length) {
//     if(length<1) return 0;
//     if (filename[0] == '-') {
//         return 0;
//     }

//     for (size_t i = 0; i < length; i++) {
//         char c = filename[i];
//         if (!(isalnum(c) || c == '-' || c == '.' || c == '_')) {
//             return 0;
//         }
//     }
//     return 1;
// }

// int is_valid_pathname(const char *pathname) {
//     // Check if the pathname is NULL or empty
//     if (pathname == NULL || pathname[0] == '\0') {
//         return 0;
//     }
//     if(pathname[0]!='/') return 0;

//     // Check if the pathname length exceeds PATH_MAX
//     if (strlen(pathname) > MAX_LEN) {
//         return 0;
//     }

//     if(strcmp(pathname, "/")==0) return 1;

//     // Check each component of the pathname
//     const char *start = pathname+1;
//     const char *ptr = pathname+1;
//     while (*ptr) {
//         if (*ptr == '/') {
//             size_t component_length = ptr - start;
//             if (!is_valid_filename(start, component_length)) {
//                 return 0;
//             }
//             start = ptr + 1;  // Move to the next component
//         }
//         ptr++;
//     }

//     int x = strlen(pathname);
//     if(pathname[x-1]=='/') return 0;

//     // Check the last component length (if pathname does not end with '/')
//     size_t component_length = ptr - start;
//     if (!is_valid_filename(start, component_length)) {
//         return 0;
//     }

//     return 1;
// }

f_info * create_file(char * pathname, int ft)
{
    f_info * newf = (f_info*)malloc(sizeof(f_info));
    if(!newf) return NULL;
    // memset(newf, 0, sizeof(f_info));
    if(!is_valid_pathname(pathname))
    {
        free(newf);
        return NULL;
    }
    memset(newf->pname, 0, MAX_LEN+4);
    newf->deleted = 0;
    strcpy(newf->pname, pathname);
    newf->phash = hash_name(newf->pname);
    newf->ftype = ft;
    
    //bssid
    newf->ssid = -1;
    newf->bssid_1 = -1;
    newf->bssid_2 = -1;

    newf->last_modified = time(NULL);
    newf->last_backup = 0;
    return newf;
}
