#include "kernel/types.h"
#include "kernel/stat.h"
#include "kernel/param.h"
#include "user/user.h"

static int failures;

static void check(char *name, int ok) {
    if (ok) {
        printf("pass: %s\n", name); 
    } else {
        printf("fail: %s\n", name); 
        failures++; 
    }
}


// delete every mute id the process may hold 
static void drop_all(void) {
    for (int i = 0; i < NOMUX; i++) {
        mutex_delete(i); 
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

// make this process fault by writing to an address 
// that is not mapped 
// the kernel will kill it, and exit status -1 
static void crash(void) {
    void (*bad)(void) = (void (*)(void))0x20000000;

    bad(); 
}

// a holder that exits normally without unlocking 
static void test_exit_releases(void) {
    int id = mutex_create("e1");

    if (fork() == 0) {
        int cid = mutex_create("e1");
        mutex_lock(cid);
        exit(0);  // exits while holding the mutex
    }
    wait(0);
    check("lock succeeds after holder exited without unlocking", mutex_lock(id) == 0);
    mutex_unlock(id); 
    drop_all(); 
}

// a process that faults while holding two mutexes must release both 
static void test_fault_releases(void) {
    int id1 = mutex_create("f1");
    int id2 = mutex_create("f2");
    int st;

    if (fork() == 0) {
        int c1 = mutex_create("f1");
        int c2 = mutex_create("f2");

        mutex_lock(c1);
        mutex_lock(c2);
        crash(); // fault while holding both 

        exit(0);  // not reached 
    }
    wait(&st);
    check("child was killed by fault", st == -1);
    check("first mutex released after fault", mutex_lock(id1) == 0);
    check("second mutex released after fault", mutex_lock(id2) == 0);
    mutex_unlock(id1);
    mutex_unlock(id2);
    drop_all(); 
}

// a process already queued for a mutex must be woken when the holder faults
// the holder sleeps for 10 ticks before faulting, so the waiter should stay blocked 
// for that long 
static void test_fault_wakes_waiter(void) {
    int p[2]; 
    int id = mutex_create("q");
    int st, r, t0, t1;
    char c; 

    pipe(p);
    if (fork() == 0) {
        int cid = mutex_create("q");

        mutex_lock(cid);
        write(p[1], "x", 1); // tell the parent that hold the mutex 
        sleep(10); // give parent time to queue 
        crash();
        exit(0);
    }
    read(p[0], &c, 1); // child now holds the mutex 
    t0 = uptime(); 
    r = mutex_lock(id); // blocks until the child dies 
    t1 = uptime();
    wait(&st);

    check("waiter acquired the mutex after holder faulted", r == 0); 
    check("waiter stayed blocked while holder was alive", t1 - t0 >= 5);
    check("holder was killed by fault", st == -1); 
    mutex_unlock(id);
    close(p[0]);
    close(p[1]);
    drop_all(); 
}

// a process killed while blocked in mutex_lock must leave the wait 
static void test_kill_in_lock(void) {
    int id = mutex_create("k");
    int pid, st;

    mutex_lock(id); // parent holds mutex so child blocks 
    pid = fork();

    if (pid == 0) {
        int cid = mutex_create("k");
        mutex_lock(cid); // blocks here until killed 
        exit(0); 
    }
    sleep(10); // let the child block 
    kill(pid);
    wait(&st);

    check("killed waiter left mutex_lock", st == -1);
    check("holder can still unlock", mutex_unlock(id) == 0);
    check("mutex usable after waiter was killed", mutex_lock(id) == 0 && mutex_unlock(id) == 0);
    drop_all(); 
}

// a process killed while blocked in cv_wait must stop waiting 
static void test_kill_in_cv_wait(void) {
    int p[2];
    int id = mutex_create("w");
    int pid, st;
    char c;

    pipe(p);
    pid = fork(); 

    if (pid == 0) {
        int cid = mutex_create("w");
        mutex_lock(cid);
        write(p[1], "x", 1); // tell the parent that hold the mutex 
        cv_wait(cid); // waits forever, nobody signals 
        exit(0);
    }
    read(p[0], &c, 1);
    mutex_lock(id); // only succeeds once the child is in cv wait 
    mutex_unlock(id);
    kill(pid);
    wait(&st); 

    check("killed waiter before cv_wait", st == -1); 
    check("mutex usable after waiter killed in cv_wait", mutex_lock(id) == 0 && cv_signal(id) == 0
    && mutex_unlock(id) == 0);
    close(p[0]);
    close(p[1]);
    drop_all(); 
}

// a waiter that has been signalled but is stuck re-taking the mutex is killed 
// The signaler keeps the mutex, so the waiter is blocked in the retake loop 
static void test_kill_in_retake(void) {
    int p[2];
    int id = mutex_create("t");
    int pid, st;
    char c;

    pipe(p);
    pid = fork(); 

    if (pid == 0) {
        int cid = mutex_create("t");
        mutex_lock(cid);
        write(p[1], "x", 1); // tell the parent that hold the mutex 
        cv_wait(cid); 
        exit(0);
    }
    read(p[0], &c, 1);
    mutex_lock(id); // the child is now inside cv_wait 
    cv_signal(id); // wake it, it must now wait for our mutex 
    sleep(5);  // let it reach retake loop 
    kill(pid);
    check("signaler can unlock while waiter is being killed", mutex_unlock(id) == 0); 
    wait(&st); 
    
    check("killed waiter exited", st == -1); 
    check("mutex left unlocked and usable", mutex_lock(id) == 0 && mutex_unlock(id) == 0);
    close(p[0]);
    close(p[1]);
    drop_all(); 
}

// killed processes must not leak mutex slots. Kill more processes than
// there are global slots, so a leak would eventually make a create fail 
static void test_kill_cleanup_refs(void) {
    int p[2];
    int bad = 0; 
    int pid, st;
    char c;

    pipe(p);
    for (int i = 0; i < MUX_MAXNUM + 4; i++) {
        pid = fork(); 
        if (pid == 0) {
            char name[3];

            if (mutex_create(nm(name, i)) < 0) {
                exit(1);  // create failed, report it 
            }
            write(p[1], "x", 1); // tell parent mutex exists 
            sleep(1000); // wait to be killed 
            exit(0); 
        }
        read(p[0], &c, 1); // blocks until child has created its mutex 
        kill(pid);
        wait(&st);
        if (st != -1) {
            bad++; 
        }
    }
    check("killed processes leak no mutexes", bad == 0);
    close(p[0]);
    close(p[1]); 
}

int main(void) {
    test_exit_releases();
    test_fault_releases();
    test_fault_wakes_waiter();
    test_kill_in_lock();
    test_kill_in_cv_wait();
    test_kill_in_retake();
    test_kill_cleanup_refs(); 

    if (failures) {
        printf("muxlvl3: %d failed\n", failures);
        exit(1); 
    }
    printf("mutex test 3: all passed\n");
    exit(0); 
}