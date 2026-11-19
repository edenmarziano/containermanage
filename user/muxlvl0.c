#include "kernel/types.h"
#include "kernel/stat.h"
#include "kernel/param.h"
#include "user/user.h"

static int failures; 

static void check(char *name, int ok) {
    if (ok) {
        printf("Pass: %s\n", name); 
    } else {
        printf("fail: %s\n, name"); 
        failures++; 
    }
}

// create a unique two letter name for index i 
static char *nm(char *buf, int i) {
    buf[0] = 'a' + i % 26;
    buf[1] = 'a' + i / 26;
    buf[2] = 0; 
    return buf 
}


static void drop_all(void){
    for (int i = 0; i < NOMUX; i++) {
        mutex_delete(i);
    }
}

static int go[2];
static int ready[2];
static int holders_ok;
static int nholders; 

// forks one child that creates names first...first n + 1 , reports then blocks 
static void child_holder(int first, int n) {
    char name[3], r = 'k';
    int pid = fork();

    if (pid < 0) {
        holders_ok = 0; 
        return; 
    }
    if (pid == 0) {
        for (int j = 0; j < n; j++)
    }
}