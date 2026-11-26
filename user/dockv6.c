#include "kernel/types.h"
#include "kernel/fcntl.h" // opening flags 
#include "user/user.h"

int
main(int argc, char *argv[])
{
    if(argc != 2){
        fprintf(2, "Usage: dockv6 config.json\n");
        exit(1);
    }

    // open the configuration file
    int fd = open(argv[1], O_RDONLY);
    // error neg relsult means opening failed 
    if(fd < 0){
        fprintf(2, "dockv6: cannot open %s\n", argv[1]);
        exit(1);
    }

    char buf[128]; // temp buffer for file bytes
    int n;// number of bytes returned by read

    while((n = read(fd, buf, sizeof(buf))) > 0)
    {
        int sent = 0; // number of bytes sent so far
        while(sent < n)
        {
            int written = write(1, buf + sent, n - sent);
            if(written <= 0){
                fprintf(2, "dockv6: write error\n");
                close(fd);
                exit(1);
            }
            else{
                sent += written; // update the number of bytes sent
            }
            

        }


    }

    if (n < 0) {
        fprintf(2, "dockv6: read error\n");
        close(fd);
        exit(1);
    }

    close(fd);
    exit(0);


}