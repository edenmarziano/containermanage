#include "kernel/types.h"
#include "kernel/stat.h"
#include "kernel/fcntl.h"
#include "user/user.h"


int main(void)
{

// testing setroot 
if(cm_setroot("/",1) != -1){

    printf("Failure !");
    exit(1);
}
else{
    
    printf("PASS: setroot rejected outside a container\n");

}

// create test dirc 

mkdir("cmroot");
mkdir("cmroot/sub");


int pid = fork();
if(pid < 0)
{
    printf("Failure ! fork failed");
    exit(1);
}
else if (pid == 0)
{
    // child process
    if (cm_create_and_enter() != 0) {
        printf("FAIL: create and enter\n");
        exit(1);
    }
    // These calls must fail without changing the filesystem root.
if (cm_setroot("cmroot", 6) != -1 ||
    cm_setroot("/cmroot", 1) != -1 ||
    cm_setroot("/cmroot", 0) != -1 ||
    cm_setroot("/missing_cm", strlen("/missing_cm")) != -1 ||
    cm_setroot("/README", strlen("/README")) != -1) {
    printf("FAIL: invalid setroot arguments accepted\n");
    exit(1);
}
printf("PASS: invalid setroot arguments rejected\n");



    if (cm_setroot("/cmroot", strlen("/cmroot")) != 0) {
    printf("FAIL: setroot\n");
    exit(1);
}

// Relative lookup verifies that cwd moved into cmroot
int fd = open("sub", O_RDONLY);
if (fd < 0) {
    printf("FAIL: cwd was not moved to the new root\n");
    exit(1);
}
close(fd);

// Absolute lookup verifies that "/" now means cmroot
fd = open("/sub", O_RDONLY);
if (fd < 0) {
    printf("FAIL: absolute path inside container\n");
    exit(1);
}
close(fd);

// README exists in the host root, but not inside cmroot
fd = open("/README", O_RDONLY);
if (fd >= 0) {
    close(fd);
    printf("FAIL: accessed host README\n");
    exit(1);
}

printf("PASS: restricted root and cwd\n");

// Move up repeatedly from a directory inside the container
if (chdir("/sub") < 0 || chdir("../../..") < 0) {
    printf("FAIL: navigating with ..\n");
    exit(1);
}

// README exists outside the container and must remain inaccessible
fd = open("README", O_RDONLY);
if (fd >= 0) {
    close(fd);
    printf("FAIL: escaped root using ..\n");
    exit(1);
}
printf("PASS: .. cannot escape root\n");

int child = fork();
if (child < 0) {
    printf("FAIL: inheritance fork\n");
    exit(1);
}

if (child == 0) {
    // The grandchild must inherit the restricted root.
    int inherited_fd = open("/README", O_RDONLY);
    if (inherited_fd >= 0) {
        close(inherited_fd);
        exit(1);
    }

    inherited_fd = open("/sub", O_RDONLY);
    if (inherited_fd < 0)
        exit(1);

    close(inherited_fd);
    // Narrow the inherited root from cmroot to cmroot/sub
    if (cm_setroot("/sub", strlen("/sub")) != 0)
        exit(1);

    // Repeated ".." must stay at the new root
    if (chdir("../../..") < 0)
        exit(1);

    // "/sub" would exist if we had escaped back to cmroot
    inherited_fd = open("sub", O_RDONLY);
    if (inherited_fd >= 0) {
        close(inherited_fd);
        exit(1);
    }

    exit(0);
}

int child_status;
if (wait(&child_status) < 0 || child_status != 0) {
    printf("FAIL: fork inheritance or narrower child root\n");
    exit(1);
}
printf("PASS: fork inheritance and narrower child root\n");
    exit(0);
}
// parent process
    int status;
if (wait(&status) < 0 || status != 0) {
  printf("FAIL: container entry\n");
  exit(1);
}

printf("PASS: container entry\n");
exit(0);

}