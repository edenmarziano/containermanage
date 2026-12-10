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
// i = 0 -> "aa", i = 1 -> "ba"
static char *nm(char *buf, int i) {
    buf[0] = 'a' + i % 26;
    buf[1] = 'a' + i / 26;
    buf[2] = 0; 
    return buf;  
}


// delete every mutex id the process might hold 
static void drop_all(void){
    for (int i = 0; i < NOMUX; i++) {
        mutex_delete(i);
    }
}

// holder children are processes that keep mutexes alive util released

static int go[2]; // parent -> holders one byte releases one holder 
static int ready[2]; // holders -> parent: 'k' if all creates worked 
static int holders_ok; // 1 while every holder succeeded
static int nholders; // how many holder children currently alive 

// forks one child that creates names first...first n + 1 , reports then blocks 
// until parent releases it 
static void child_holder(int first, int n) {
    char name[3], r = 'k';
    int pid = fork();

    if (pid < 0) { // fork failed 
        holders_ok = 0; 
        return; 
    } 
    if (pid == 0) { // child 
        for (int j = 0; j < n; j++) {
            if (mutex_create(nm(name, first + j)) < 0) {
                r = 'F';  // create failed 
            }
        }
        write(ready[1], &r, 1);  // tell parent done creating 
        read(go[0], &r, 1); // block until parent writes 
        exit(0);  // exit frees all mutexes 
    }
    read(ready[0], &r, 1); // wait until child made its mutexes

    if (r != 'k') {
        holders_ok = 0; 
    }
    nholders++; 
}

// create holders that together own total distinct mutex names 
static void fill(int total) {
    holders_ok = 1;
    nholders = 0; 

    for (int first = 0; first < total; first += NOMUX) {
        int n = NOMUX;  // each holder takes up to NOMUX names 
        if (total - first < NOMUX) {
            n = total - first; // last holder may take fewer 
        }
        child_holder(first, n); 
    }
}

// let every holder exit (which frees its mutexes) and wait for them
static void release(void) {
    char buf[MUX_MAXNUM]; 
    memset(buf, 'x', sizeof(buf));
    write(go[1], buf, nholders); // one byte per holder wakes each one 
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

// make two mutexes with same name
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

// create must reject invalid names 
static void test_invalid_names(void) {
    int id;

    check("null name rejected", mutex_create(0) == -1);
    check("empty name rejected", mutex_create("") == -1);
    check("16 char name rejected", mutex_create("0123456789abcdef") == -1);
    id = mutex_create("abcdefghijklmno");
    check("15 char name excepted", id >= 0);
    drop_all();
}

// one process can hold at most NOMUX mutexes, a delete frees a slot 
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

// delete must reject ids that are invalid or not currently held 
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

// the whole system can only hold MUX_MAXNUM mutexes
static void test_global_limit(void) {
    fill(MUX_MAXNUM); 
    check("maxnum mutexes created across processes", holders_ok);
    check("create fails when table is full", mutex_create("zz") == -1);
    release(); 
    check("slots free again after holders exit", mutex_create("zz") >= 0);
    drop_all(); 
}
// reference counting , a slot shared by two processes 
// must survive one of them deleting it
static void test_shared_refcount(void) {
    int sid = mutex_create("shared");
    int st; 

    if (fork() == 0) { // child creates and deletes same name 
        int id = mutex_create("shared");
        exit(!(id >= 0 && mutex_delete(id) == 0)); 
    }
    wait(&st);
    check("child can create and delete a name the parent holds", st == 0); 

    // the parent still holds shared , so MAX_MUXNUM -1 other names can fill the table exactly. 
    // if the child's delete had freed the slot early, the create below 
    // would succeed instead of failing 
    fill(MUX_MAXNUM - 1); 
    check("other names created", holders_ok);
    check("slot still held after child's delete", mutex_create("zz") == -1); 
    release();
    mutex_delete(sid);
    drop_all(); 
}

// children that exit wihout deleting must not leak mutexes. We run more 
// children than there are global slots, so any leak eventually 
// make a create fail 
static void test_exit_cleanup(void) {
    int bad = 0; 
    int st = 0; 

    for (int i = 0; i < 2 * MUX_MAXNUM; i++) {
        if (fork() == 0) {
            char name[3]; 
            exit(mutex_create(nm(name, i)) < 0); // exit status 1 if crate failed 
        }
        wait(&st);
        if (st != 0) {
            bad++; 
        }
    }
    check("exited children leak no mutexes", bad == 0); 
}

// exec must drop the old images mutxes, exit() would clean up a leak anyway
// check the new image , it must be able to create NOMUX mutexes, which is impossible
// if the old references were still in its table 
static void test_exec_cleanup(void) {
    char *args[] = {"muxlvl0", "--post", 0}; // "--post" selects the check at the top of main 
    int bad = 0; 
    int st; 

    for (int i = 0; i < MUX_MAXNUM / NOMUX + 2; i++) {
        if (fork() == 0) {
            char name[3]; 
            for (int j = 0; j < NOMUX; j++) { // fill this childs whole table 
                mutex_create(nm(name, i * NOMUX + j)); 
            }
            exec("/muxlvl0", args); // replace the image with a fresh copy of this program 
            exit(2);  // only reached if exec failed 
        }
        wait(&st);
        if (st != 0) { // 1 = new image 
            // couldnt create mutexes, 2 = exec failed 
            bad++; 
        }
    }
    check("exec drops the old image's mutex", bad == 0); 
}


int main(int argc, char *argv[]) {
    // re - execed copy: try to create NOMUX mutexes and report result via the exit status 
    // does nothing else 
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
    exit(0); 
}