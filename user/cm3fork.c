#include "kernel/types.h"
#include "user/user.h"



// lvl 3 test 
//run this program as the container's init through cm
//With nproc=1, init occupies the only slot and fork() should be blocked
//With nproc=2, one slot is available and fork() should succeed
//Comparing the two runs checks that the configured limit survives exec()

int
main(void)
{
    int pid = fork();

    if (pid < 0) {
        printf("fork blocked\n");
        exit(0);
    }

    if (pid == 0)
        exit(0);

    int status;
    if (wait(&status) != pid || status != 0) {
        fprintf(2, "cm3fork: child did not exit cleanly\n");
        exit(1);
    }

    printf("fork succeeded\n");
    exit(0);
}