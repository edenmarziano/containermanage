#include "kernel/types.h"
#include "kernel/stat.h"
#include "kernel/param.h"
#include "kernel/fcntl.h"
#include "user/user.h"

#define NCHILD 4 // processes that update the shared counter at once 
#define ITERS 10 // increments each process performs 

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

// counter file : a read modify  write that is not safe without a lock
// there is no shared memory yet so the shared counter lives in a file
// updating it takes read, add, write , so two processes can 
// overlap and lose an update unless a mutex serializes them 
// read the counter from the file 
static int counter_get(void) {
    int v = 0; 
    int fd = open("ctr", O_RDONLY); 

    if (fd >= 0) {
        read(fd, &v, sizeof(v));
        close(fd); 
    }
    return v; 
}

// overwrite the counter in the file 
static void counter_set(int v) {
    int fd = open("ctr", O_CREATE | O_RDWR);
    write(fd, &v, sizeof(v));
    close(fd); 
}

// add one to the counter
// sleep makes race conditions possible without locks 
static void counter_add(void) {
    int v = counter_get();
    sleep(1);
    counter_set(v + 1); 
}

// start nchild children that each add ITERS times, optionally holding 
// the mutex around each add , returns the final counter value 
static int run_counter(int use_lock) {
    counter_set(0); // start from zero 
    for (int c = 0; c < NCHILD; c++) {
        if (fork() == 0) {
            int id = mutex_create("ctr"); // each child creates create it own mutex 

            for (int i = 0; i < ITERS; i++) {
                if (use_lock) {
                    mutex_lock(id); // one child at a time 
                }
                counter_add(); // critical section 
                if (use_lock) {
                    mutex_unlock(id); 
                }
            }
            exit(0); 
        }
    }
    for (int c = 0; c < NCHILD; c++) { // wait for every child to finish 
        wait(0); 
    }
    return counter_get(); 
}

// lock and unlock when no competing 
static void test_uncontended(void) {
    int id = mutex_create("u"); 

    check("lock succeeds", mutex_lock(id) == 0);
    check("unlock succeeds", mutex_unlock(id) == 0);
    check("lock again after unlock", mutex_lock(id) == 0);
    check("unlock again", mutex_unlock(id) == 0);
    drop_all(); 
}

// reject invalid ids 
static void test_invalid(void) {
    int id = mutex_create("v");
    mutex_delete(id);

    check("lock id -1 fails", mutex_lock(-1) == -1);
    check("lock id nomux fails", mutex_lock(NOMUX) == -1);
    check("lock deleted id fails", mutex_lock(id) == -1);
    check("unlock id -1 fails", mutex_unlock(-1) == -1);
    check("unlock deleted id fails", mutex_unlock(id) == -1);
}

// should not unlock a mutex that nobody holds 
static void test_unlock_unlocked(void) {
    int id = mutex_create("n");

    check("unlock of unlocked mutex fails", mutex_unlock(id) == -1);
    drop_all(); 
}

// ensure no increments are lost , so final count 
// is exactly NCHILD * ITERS
static void test_mutual_exclusion(void) {
    int expected = NCHILD * ITERS; 
    int without = run_counter(0);
    int with = run_counter(1);

    printf("info: without lock counter =%d (expected %d if no race)\n", without, expected);
    check("counter exact with lock", with == expected);
    unlink("ctr"); 
}

// a contender needs to actually block 
// it cannot get the lock until the holder unlocks 
// the child records the clock tick at which it got the lock
// that tick cant be earlier than the parents unlock 
static void test_contender_blocks(void){
    int p[2]; 
    int id = mutex_create("b");
    int unlock_tick = 0; 
    int acquire_tick = 0; 

    pipe(p); // carry childs tick back to parent 
    mutex_lock(id); // parent takes the lock first 
    if (fork() == 0) {
        int cid = mutex_create("b"); // childs own id for same mutex 
        int t; 
        mutex_lock(cid); // block while parent holds it 
        t = uptime(); // tick at ehich the lock acquired 
        write(p[1], &t, sizeof(t));
        mutex_unlock(cid); 
        exit(0); 
    }
    close(p[1]); // parent keeps only read end 
    sleep(10); // give the child time to reach and block in mutex_lock
    unlock_tick = uptime(); // record time before unlocking 
    mutex_unlock(id); // let child through 
    read(p[0], &acquire_tick, sizeof(acquire_tick));
    wait(0);
    check("child acquired only after parent unlocked", acquire_tick >= unlock_tick);
    close(p[0]);
    drop_all(); 
}

// several processes queue on a held lock, every one of them must eventually get through 
static void test_all_waiters_wake(void) {
    int p[2];
    int id = mutex_create("w");
    int got = 0; 
    char c; 

    pipe(p); // each child writes one byte once it has the lock 
    mutex_lock(id); // parent holds the lock so children must queue 
    for (int i = 0; i < 3; i++) {
        if (fork() == 0) {
            int cid = mutex_create("w");
            mutex_lock(cid); // blocks until the parent unlocks, then 
            write(p[1], "x", 1);
            mutex_unlock(cid); // passes lock onto waiter 
            exit(0); 
        }
    }
    sleep(10); // let the children block 
    mutex_unlock(id);
    close(p[1]); // read loop ends once all children exit 
    while (read(p[0], &c, 1) == 1) {
        got++; // count children that got the lock 
    }
    for (int i = 0; i < 3; i++) {
        wait(0); 
    }
    check("all 3 waiters acquired in turn", got == 3);
    close(p[0]); 
    drop_all(); 
}

static void test_unlock_by_nonowner(void) {
    int id = mutex_create("o");
    int st; 

    mutex_lock(id);

    if (fork() == 0) {
        int cid = mutex_create("o");
        if (mutex_unlock(cid) == -1) { // child is not owner of lock so this must fail 
            exit(0); 
        }
        exit(1); 
    }
    wait(&st);
    check("non-owner unlock refused", st == 0);
    mutex_unlock(id); // real owner unlocks 
    drop_all(); 
}

int main (void) {
    test_uncontended();
    test_invalid();
    test_unlock_unlocked();
    test_mutual_exclusion();
    test_contender_blocks();
    test_all_waiters_wake();
    test_unlock_by_nonowner();

    if (failures) {
        printf("muxlvl1: %d failed\n", failures); 
        exit(1); 
    }
    printf("mutex test 1: all passed \n");
    exit(0); 
}