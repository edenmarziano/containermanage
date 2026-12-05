#include "kernel/types.h"
#include "user/user.h"

// note to self 
// this test checks whether cm_maxproc() applies the limit to a child that was already alive when the parent set it

int
main(void)
{
    int fd[2], status;
    char byte;

    if (cm_create_and_enter() != 0 || pipe(fd) < 0)
        exit(1);

    int pid = fork();
    if (pid < 0)
        exit(1);

    if (pid == 0) {
        close(fd[1]);
        int n = read(fd[0], &byte, 1);
        close(fd[0]);

        // EOF tells the child the parent has attempted to set the limit
        if (n != 0)
            exit(1);

        int extra = fork();
        if (extra == 0)
            exit(0);
        if (extra > 0) {
            wait(0);
            exit(1);
        }
        exit(0);
    }

    close(fd[0]);
    // The parent and its existing child already need two slots
    int setup_ok = cm_maxproc(1) == -1 && cm_maxproc(2) == 0;
    close(fd[1]);

    if (wait(&status) != pid || status != 0 || !setup_ok) {
        printf("FAIL: limit for existing child\n");
        exit(1);
    }

    printf("PASS: existing child shares the process limit\n");
    exit(0);
}