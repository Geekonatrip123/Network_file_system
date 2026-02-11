#include "header.h"
#include "../common/headers.h"

void read_from_ss(int sock)
{
    RESPONSE resp;
    printf("size of resp: %d\n", sizeof(resp));
    int curpack = 0;
    while (1)
    {
     //   printf("pack: %d\n", ++curpack);
        // int br = recv(sock, (void *)&resp, sizeof(resp), 0);
        ssize_t tbr = 0;
        ssize_t bl = sizeof(resp);
        char *buffer = (char *)&resp;
        while (bl > 0) {
            ssize_t br = recv(sock, buffer + tbr, bl, 0);
            if (br <= 0 ) {
                perror("recv");
                return;
            }
            tbr += br;
            bl -= br;
        }
      //  printf("tbr: %d\n", tbr);
        if (resp.Error_Code)
        {

            printf(RED "Error Code: %d\n" reset, resp.Error_Code);
            // return;
        }
        printf("%s", resp.Response_Data);
        if (resp.done)
    {close(sock);
            return;}
    }
}