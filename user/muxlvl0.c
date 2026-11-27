#include "kernel/types.h"
#include "kernel/stat.h"
#include "kernel/param.h"
#include "user/user.h"

static int failures; 

static void check(char *name, int ok) {
    if (ok) {
        printf("Pass: %s\n", name); 
    } else {
        printf("fail: %s\n", name); 
        failures++; 
    }
}

// create a unique two letter name for index i 
static char *nm(char *buf, int i) {
    buf[0] = 'a' + i % 26;
    buf[1] = 'a' + i / 26;
    buf[2] = 0; 
    return buf;  
}


static void drop_all(void){
    for (int i = 0; i < NOMUX; i++) {
        mutex_delete(i);
    }
}

// 
static int go[2]; // parent -> holders one byte releases one holder 
static int ready[2]; // holders -> parent: 'k' if all creates worked 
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
        for (int j = 0; j < n; j++) {
            if (mutex_create(nm(name, first + j)) < 0) {
                r = 'F'; 
            }
        }
        write(ready[1], &r, 1); 
        read(go[0], &r, 1);
        exit(0); 
    }
    read(ready[0], &r, 1);

    if (r != 'k') {
        holders_ok = 0; 
    }
    nholders++; 
}

static void fill(int total) {
    holders_ok = 1;
    nholders = 0; 

    for (int first = 0; first < total; first += NOMUX) {
        int n = NOMUX; 
        if (total - first < NOMUX) {
            n = total - first; 
        }
        child_holder(first, n); 
    }
}

static void release(void) {
    char buf[MUX_MAXNUM]; 
    memset(buf, 'x', sizeof(buf));
    write(go[1], buf, nholders); 
    for (int i = 0; i < nholders; i++) {
        wait(0); 
    }
    nholders = 0; 
}

static void test_basic(void) {
    int a = mutex_create("a");
    int b = mutex_create("b"); 

    check("create returns valid, distinct ids", a >= 0 && b >= 0 && a != b);
    drop_all(); 
}

static void test_same_name(void) {
    int i1 = mutex_create("same");
    int i2 = mutex_create("same"); 

    check("same name, same process: same id", i1 >= 0 && i1 == i2); 
    check("one delete releases it", mutex_delete(i1) == 0); 
    check("second delete fails", mutex_delete(i1) == -1);

    fill(MUX_MAXNUM);
    check("no extra global slot consumed", holders_ok);
    release();
    drop_all(); 
}

static void test_invalid_names(void) {
    int id;

    check("null name rejected", mutex_create(0) == -1);
    check("empty name rejected", mutex_create("") == -1);
    check("16 char name rejected", mutex_create("0123456789abcdef") == -1);
    id = mutex_create("abcdefghijklmno");
    check("15 char name excepted", id >= 0);
    drop_all();
}

static void test_per_process_limit(void) {
    char name[3];
    int ok = 1;
    for (int i = 0; i < NOMUX; i++) {
        if (mutex_create(nm(name, i)) < 0) {
            ok = 0; 
        }
    }
    check("NOMUXES create succeed", ok);
    check("create beyond NOMUX fails", mutex_create("zz") == -1);
    mutex_delete(0);
    check("slot reusable after delete", mutex_create("zz") >= 0);
    drop_all(); 
}

static void test_bad_delete(void) {
    int id;

    drop_all(); 
    check("delete id -1 fails", mutex_delete(-1) == -1);
    check("delete id NOMUX fails", mutex_delete(NOMUX) == -1);
    check("delete huge id fails", mutex_delete(1000) == -1);
    check("delete never-created id fails", mutex_delete(0) == -1);
    id = mutex_create("del");
    check("valid delete succeeds", mutex_delete(id) == 0);
    check("double delete fails", mutex_delete(id) == -1);
}


static void test_global_limit(void) {
    fill(MUX_MAXNUM); 
    check("maxnum mutexes created across processes", holders_ok);
    check("create fails when table is full", mutex_create("zz") == -1);
    release(); 
    check("slots free again after holders exit", mutex_create("zz") >= 0);
    drop_all(); 
}

static void test_shared_refcount(void) {
    int sid = mutex_create("shared");
    int st; 

    if (fork() == 0) {
        int id = mutex_create("shared");
        exit(!(id >= 0 && mutex_delete(id) == 0)); 
    }
    wait(&st);
    check("child can create and delete a name the parent holds", st == 0); 

    fill(MUX_MAXNUM - 1); 
    check("other names created", holders_ok);
    check("slot still held after child's delete", mutex_create("zz") == -1); 
    release();
    mutex_delete(sid);
    drop_all(); 
}

static void test_exit_cleanup(void) {
    int bad = 0; 
    int st = 0; 

    for (int i = 0; i < 2 * MUX_MAXNUM; i++) {
        if (fork() == 0) {
            char name[3]; 
            exit(mutex_create(nm(name, i)) < 0); 
        }
        wait(&st);
        if (st != 0) {
            bad++; 
        }
    }
    check("exited children leak no mutexes", bad == 0); 
}

static void test_exec_cleanup(void) {
    char *args[] = {"muxlvl0", "--post", 0};
    int bad = 0; 
    int st; 

    for (int i = 0; i < MUX_MAXNUM / NOMUX + 2; i++) {
        if (fork() == 0) {
            char name[3]; 
            for (int j = 0; j < NOMUX; j++) {
                mutex_create(nm(name, i * NOMUX + j)); 
                exec("/muxlvl0", args);
                exit(2); 
            }
        }
        wait(&st);
        if (st != 0) {
            bad++; 
        }
    }
    check("exec drops the old image's mutex", bad == 0); 
}


int main(int argc, char *argv[]) {
    if (argc > 1 && strcmp(argv[1], "--post") == 0) {
        char name[3];

        for (int j = 0; j < NOMUX; j++) {
            if(mutex_create(nm(name, 100 + j)) < 0) {
                exit(1); 
            }
        }
        exit(0); 
    }

    pipe(go);
    pipe(ready);

    test_basic();
    test_same_name();
    test_invalid_names(); 
    test_per_process_limit(); 
    test_bad_delete();
    test_global_limit();
    test_shared_refcount(); 
    test_exit_cleanup(); 
    test_exec_cleanup(); 

    if (failures) {
        printf("mutextest: %d failed\n", failures);
    } else {
        printf("mutextest: all passed\n"); 
    }
}