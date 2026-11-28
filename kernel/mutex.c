#include "types.h"
#include "param.h"
#include "memlayout.h"
#include "riscv.h"
#include "spinlock.h"
#include "proc.h"
#include "defs.h"

struct mutex {
    char name[MUX_NAMELEN]; // name for mutex 
    int refcnt; // slot free when = 0 
    int locked; // 1 while process holds the mutex 
    struct proc *owner; // holder only valid when locked 
    int cv; // sleep channel 
}; 

// global table of all mutexes in system 
static struct mtable {
    struct spinlock lock; // spinlock guarding accesses to mux 
    struct mutex mux[MUX_MAXNUM]; // array of all mutexes the kernel can hold 
} mtable; 

void muxinit(void) {
    initlock(&mtable.lock, "mtable"); // set up tables spinlock 
}

// returns process mutex id 
int muxcreate(char *name) {
    struct proc *p = myproc(); // calling process 
    int slot = -1; // index in mtable.mux of a mutex with this name 
    int freeslot = -1; // index of first unused entry in mtable.mux 
    int freeid = -1; // first unused id in the processes own table 

    acquire(&mtable.lock); // lock the global table while reading 

    // go through global table for name match and free entry 
    for (int i = 0; i < MUX_MAXNUM; i++) {
        if (mtable.mux[i].refcnt == 0) { // unused entry 
            if (freeslot < 0){ // save first free slot 
                freeslot = i; 
            }
        } else if (strncmp(mtable.mux[i].name, name, MUX_NAMELEN) == 0) {
            slot = i; // mutex with this name already exists 
        }
    }

    // if mutex exists, check if the process already has it 
    if (slot >= 0) {
        for (int i = 0; i < NOMUX; i++) {
            if (p->muxes[i] == &mtable.mux[slot]) { // process already points at it 
                release(&mtable.lock); // done with the table 
                return i;  // return the id it already has 
            }
        }
    }

    // find unused id in process table 
    for (int i = 0; i < NOMUX; i++) {
        if (p->muxes[i] == 0) { // id unused 
            freeid = i; 
            break; 
        }
    }
    if (freeid < 0) { // process already has NOMUX mutexes 
        release(&mtable.lock);
        return -1; 
    }

    // if no mutex has this name yet, claim a global entry for it 
    if (slot < 0) {
        if (freeslot < 0) { // global table is full 
            release(&mtable.lock);
            return -1; 
        }
        slot = freeslot; // use free entry found 
        safestrcpy(mtable.mux[slot].name, name, MUX_NAMELEN); // store the name 
    }

    // record new reference 
    mtable.mux[slot].refcnt++; 
    p->muxes[freeid] = &mtable.mux[slot];
    release(&mtable.lock);
    return freeid; // id the process will use 
}

static void muxrelease(struct proc *p, int id) {

    struct mutex *m = p->muxes[id]; // global mutex for this id 

    p->muxes[id] = 0;  // id is unused for the process 
    if (m->locked && m->owner == p) {
        m->locked = 0;
        m->owner = 0; 
        wakeup(m); 
    }
    if (--m->refcnt == 0) {
        memset(m, 0, sizeof(*m)); // clear entry so the slot is free 
    }
}

int muxdelete(int id) {
    struct proc *p = myproc(); // calling process 

    if (id < 0 || id >= NOMUX ) { // id outside per process table 
        return -1; 
    }
    acquire(&mtable.lock); // lock the table before reading 
    if (p->muxes[id] == 0) { // id was never created or already deleted 
        release(&mtable.lock);
        return -1; 
    }
    muxrelease(p, id); // drop reference 
    release(&mtable.lock);
    return 0; 
}

void muxcleanup(struct proc *p) {
    int id;

    acquire(&mtable.lock); // hold the lock 
    for (id = 0; id < NOMUX; id++) {
        if (p->muxes[id]) { // skip unused ids 
            muxrelease(p, id); // drop reference 
        }
    }
    release(&mtable.lock); 
}

int muxlock(int id) {
    struct proc *p = myproc();
    struct mutex *m;

    // protect table 
    acquire(&mtable.lock); 

    // reject invalid ids 
    if (id < 0 || id >= NOMUX || (m = p->muxes[id]) == 0) {
        release(&mtable.lock);
        return -1; 
    }

    // dont lock mutex already held by process
    if (m->locked && m->owner == p) {
        release(&mtable.lock);
        return -1; 
    }

    // wait until mutex is free 
    while (m->locked) {
        // if killed while waiting give up instead of blocking again 
        if (killed(p)) {
            release(&mtable.lock);
            return -1; 
        }
        // sleep on mutex until available 
        sleep(m, &mtable.lock); 
    }
    // mutex is free hold the lock 
    m->locked = 1; 
    m->owner = p; 
    release(&mtable.lock);
    return 0; 
}

int muxunlock(int id) {
    struct proc *p = myproc(); 
    struct mutex *m;

    // protect table 
    acquire(&mtable.lock);
    // reject the call if id invalid and refuse nonowners
    if (id < 0 || id >= NOMUX || (m = p->muxes[id]) == 0 || !m->locked || m->owner != p) {
        release(&mtable.lock);
        return -1; 
    }
    // set mutex to free
    m->locked = 0; 
    m->owner = 0; 
    // wake all processes sleeping on this mutex
    wakeup(m); 
    // release global lock table
    release(&mtable.lock); 
    return 0; 
}

// release mutex and wait for the signal, then retake the mutex
// 
int muxcvwait(int id) {
    struct proc *p = myproc();
    struct mutex *m; 

    acquire(&mtable.lock); 
    // invalid id or caller does not hold the mutex 
    if (id < 0 || id >= NOMUX || (m = p->muxes[id]) == 0 || !m->locked || m->owner != p) {
        release(&mtable.lock);
        return -1; 
    }

    m->locked = 0;  // release the mutex 
    m->owner = 0; 
    wakeup(m);  // let any process waiting to lock in 
    sleep(&m->cv, &mtable.lock); // block on the condition 
 
    if (killed(p)) { // kill wakes sleepers 
        release(&mtable.lock);
        return -1; 
    }

    while (m->locked) { // retake the mutex and wait if someone else has it 
        if (killed(p)) {
            release(&mtable.lock); 
            return -1; 
        }
        sleep(m, &mtable.lock); 
    }
    m->locked = 1; 
    m->owner = p; 
    release(&mtable.lock); 
    return 0; 
}

// wake every process waiting on this mutex's condition 
int muxcvsignal(int id) {
    struct proc *p = myproc();
    struct mutex *m; 

    acquire(&mtable.lock);
    if (id < 0 || id >= NOMUX || (m = p->muxes[id]) == 0) {
        release(&mtable.lock); 
        return -1; 
    }
    wakeup(&m->cv); // wake all 
    release(&mtable.lock); 
    return 0; 
}