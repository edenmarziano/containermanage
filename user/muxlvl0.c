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

static char *putnum(char *p, int n) {
    char tmp[12];
    int i = 0;

    if (n == 0) {
        tmp[i++] = '0'; 
    }
    while (n > 0) {

    }
}

static void drop_all(void){
    for (int i = 0; i < NOMUX; i++) {
        mutex_delete(i);
    }
}