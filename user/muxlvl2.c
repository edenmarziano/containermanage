#include "kernel/types.h"
#include "kernel/stat.h"
#include "kernel/param.h"
#include "kernel/fcntl.h"
#include "user/user.h"

#define ROUNDS 5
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

// read an int from file 
static int getval(char *file) {
    int v = 0; 
    int fd = open(file, O_RDONLY); 

    if (fd >= 0) {
        read(fd, &v, sizeof(v));
        close(fd); 
    }
    return v; 
}


// overwrite the int stored in the file 
static void setval(char *file, int v) {
    int fd = open(file, O_CREATE | O_RDWR);
    write(fd, &v, sizeof(v));
    close(fd); 
}

// remove every file the tests use 
static void reset_files(void) {
    unlink("f_go");
    unlink("f_w");
    unlink("f_turn");
    unlink("f_pp");
}


// reject invalid ids 
static void test_invalid(void) {
    int id = mutex_create("v");
    mutex_delete(id);

    check("cv_wait id -1 fails", cv_wait(-1) == -1);
    check("cv_wait id nomux fails", cv_wait(NOMUX) == -1);
    check("cv_wait deleted id fails", cv_wait(id) == -1);
    check("cv_signal id -1 fails", cv_signal(-1) == -1);
    check("cv_signal id nomux fails", cv_signal(NOMUX) == -1);
    check("cv_signal deleted id fails", cv_signal(id) == -1);
}

// cv_wait can only work whil holding the mutex 
static void test_wait_requires_lock(void) {
    int id = mutex_create("c");
    int st; 

    check("cv_wait without holding the same mutex fails", cv_wait(id) == -1); 
    mutex_lock(id); // parent owns mutex 

    if (fork() == 0) {
        int cid = mutex_create("c");
        if(cv_wait(cid) == -1) { // child is not owner, this must fail 
            exit(0); 
        }
        exit(1); 
    }
    wait(&st);
    check("cv_wait by nonowner fails", st == 0);
    mutex_unlock(id); // real owner unlocks 
    drop_all(); 
}

// signalling with nobody waiting 
static void test_signal_no_waiters(void) {
    int id = mutex_create("s");
    check("cv_signal with no waiters succeeds", cv_signal(id) == 0); 
    mutex_lock(id);
    check("cv_signal while holding the mutex succeeds", cv_signal(id) == 0);
    check("cv_signal leaves the mutex held (unlock succeeds)", mutex_unlock(id) == 0);
    drop_all(); 
}
// a waiter gives up a mutex while waiting, sleeps until it is signaled, 
// and then wakes up holding the mutex again 
// child: lock, set f_w = 1, then wait until f_go == 1 
// parent : lock , set f_go = 1, signal, unlock
// because the child sets f_w while holding the mutex and only releases it 
// inside cv_wait, the parent can only see f_w == 1 (and get the lock) if 
// cv_wait really released the mutex 
static void test_wait_and_signal(void) {
    int id = mutex_create("r");
    int st;

    reset_files(); 
    if (fork() == 0) {
        int cid = mutex_create("r");
        mutex_lock(cid);
        setval("f_w", 1); // about to wait, set while holding mutex 

        while(getval("f_go") == 0) { // always recheck the predicate in a loop 
            if (cv_wait(cid) < 0) { // cv_wait reported error 
                exit(2); 
            }
            if (getval("f_go") == 0) { // returned before anyone signalled 
                exit(3); 
            }
        }
        if (mutex_unlock(cid) == 0) { // only the owner can unlock , proves hold the mutex 
            exit(0); 
        }
        exit(1);  // did not hold the mutex after waking 
    }
    // parent wait until child has reached cv_wait 
    // parent can only get the lock once the child has released it inside
    // cv_wait 
    mutex_lock(id); 

    while(getval("f_w") == 0) { // child has not locked 
        mutex_unlock(id);
        sleep(1);
        mutex_lock(id); 
    }
    check("cv_wait released while mutex waiting", getval("f_w") == 1); 

    setval("f_go", 1); 
    cv_signal(id);   // wake waiter 
    mutex_unlock(id); // waiter can retake mutex 
    wait(&st); 
    check("cv_wait did not return before signal", st != 3);
    check("waiter woke and returned holdng the mutex", st == 0);
    reset_files(); 
    drop_all(); 
}

// several processes wait on the same condition , every one must wakeup
// each waiter signals again before unlocking, so the test works whether
// cv_signal wakes all waiters or only one 
static void test_multiple_waiters(void) {
    int p[2]; 
    int id = mutex_create("m");
    int got = 0; 
    char c; 

    reset_files(); 
    pipe(p); 
    // each woken child writes one byte 
    for (int i = 0; i < 3; i++) {
        if (fork() == 0) {
            int cid = mutex_create("m");

            mutex_lock(cid);
            while(getval("f_go") == 0) {  
                if (cv_wait(cid) < 0) {
                    exit(1); 
                }
            }
            cv_signal(cid); // pass wakeup to any other waiter 
            write(p[1], "x", 1);
            mutex_unlock(cid);
            exit(0); 
        }
    }
    sleep(10); // let children start waiting 
    mutex_lock(id);
    setval("f_go", 1);
    cv_signal(id);  // a single signal 
    mutex_unlock(id); 
    close(p[1]);  // so the read loop ends once all children exit  

    while(read(p[0], &c, 1) == 1) {
        got++; 
    }
    for (int i = 0; i < 3; i++) {
        wait(0); 
    }

    check("all 3 waiters woke up", got == 3);
    close(p[0]); 
    reset_files(); 
    drop_all(); 
}

int main(void) {
    test_invalid();
    test_wait_requires_lock();
    test_signal_no_waiters();
    test_wait_and_signal();
    test_multiple_waiters(); 

    if (failures) {
        printf("muxlvl2: %d failed\n", failures); 
        exit(1); 
    }
    printf("mutex test 2 all passed \n");
    exit(0); 
}