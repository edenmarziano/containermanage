#include "types.h"
#include "defs.h"
#include "param.h"
#include "memlayout.h"
#include "riscv.h"
#include "spinlock.h"
#include "proc.h"
#include "defs.h"

struct mutex {
    char name[MUX_NAMELEN];
    int refcnt; 
}

static struct mtable {
    struct spinlock lock; 
    struct mutex mux[MUX_MAXNUM]; 
}

void muxinit(void) {
    initlock(&mtable.lock, "mtable"); 
}

int muxcreate(char *name) {
    struct proc *p = myproc();
    int i; 
    int slot = -1; 
    int freeslot = -1; 
    int freeid = -1; 

    acquire(&mtable.lock); 

    for (int i = 0; i < MUX_MAXNUM; i++) {
        if (mtable.mux[i].refcnt == 0) {
            if (freeslot < 0){
                freeslot = i; 
            }
        }
    }

}

static void muxrelease(struct proc *p, int id) {

    struct mutex *m = p->muxes[id];

    p->muxes[id] = 0; 
    if (--m->refcnt == 0) {
        memset(m, 0, sizeof(*m)); 
    }
}

int muxdelete(int id) {
    struct proc *p = myproc(); 

    if (id < 0 || id >= NOMUX ) {
        return -1; 
    }
    acquire(&mtable.lock); 
    if (p->muxes[id] == 0) {
        release(&mtable.lock);
        return -1; 
    }
    muxrelease(p, id); 
    release(&mtable.lock);
    return 0; 
}

void muxcleanup(struct proc *p) {
    int id;

    acquire(&mtable.lock);
    for (id = 0; id < NOMUX; id++) {
        if (p->muxes[id]) {
            muxrelease(p, id); 
        }
    }
    release(&mtable.lock); 
}