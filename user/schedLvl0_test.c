#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

int
main(void)
{
    int pid = getpid(); //getting the process id

    printf("process ID: %d\n", pid);

    int priority_num = prio_set(pid, 4); //changing the processe's priority to 4 
    printf("prio_set: %d\n", priority_num);

    if (priority_num == 0) { // checking if the system call worked 
        printf("success priority changed\n");
    } else {
        printf("failed priority didnt change\n");
    }

    exit(0);
}