#include "types.h"
#include "param.h"
#include "memlayout.h"
#include "riscv.h"
#include "spinlock.h"
#include "proc.h"
#include "defs.h"

//user address of shared memory slot i
#define SHM_VA(i) (TRAPFRAME - (NOSHM + 1) * PGSIZE + (uint64)(i) * PGSIZE)

struct shmregion {
	char  name[SHM_NAMELEN]; // name of the region
	int   refcnt;            // number of process slots mapping it; 0 = entry unused
	char *page;              // the physical page (kernel address)
};

// global table of all shared memory regions in the system
static struct {
	struct spinlock  lock; // protects the table and every p->shms[]
	struct shmregion regions[SHM_MAXNUM];
} shmtable;

void
shminit(void)
{
	initlock(&shmtable.lock, "shmtable");
}


//Copy the name argument into buf. Fails if it is NULL, a bad pointer, empty or too long
static int
argshmname(char *buf)
{
	uint64 addr;

	argaddr(0, &addr);
	if (addr == 0) return -1;// NULL name
	if (argstr(0, buf, SHM_NAMELEN) < 0) return -1;// bad pointer or too long
	if (buf[0] == 0) return -1;// empty name ""
	return 0;
}

uint64
sys_shm_get(void)
{
	char name[SHM_NAMELEN];

	if(argshmname(name) < 0){
		return 0;
	} 
	return shmget(name);
}

uint64
sys_shm_rem(void)
{
	char name[SHM_NAMELEN];

	if (argshmname(name) < 0){
		 return -1;
	}
	return shmrem(name);
}

//Drop one reference to r and free the page when nobody uses it anymore
static void
shmput(struct shmregion *r)
{
	r->refcnt--;
	if (r->refcnt == 0) {
		kfree(r->page);
		memset(r, 0, sizeof(*r)); // entry is free again
	}
}

//unmap slot i of process p from page table pt and drop the reference
static void
shmunmapslot(struct proc *p, pagetable_t pt, int i)
{
	uvmunmap(pt, SHM_VA(i), 1, 0); // 0 = don't free the page, shmput() decides
	shmput(p->shms[i]);
	p->shms[i] = 0;
}

//map the region called `name` into the calling process and return the user address of the page, or 0 on error.
uint64
shmget(char *name)
{
	struct proc      *p       = myproc();
	struct shmregion *r       = 0;
	int               slot    = -1;
	int               created = 0;
	int               i;

	acquire(&shmtable.lock);
	for (i = 0; i < SHM_MAXNUM; i++) {
		if (shmtable.regions[i].refcnt > 0 && strncmp(shmtable.regions[i].name, name, SHM_NAMELEN) == 0) {
			r = &shmtable.regions[i];
			break;
		}
	}

	//if this process already has it mapped return the same address
	if (r != 0) {
		for (i = 0; i < NOSHM; i++) {
			if (p->shms[i] == r) {
				release(&shmtable.lock);
				return SHM_VA(i);
			}
		}
	}

	//find a free slot in this process
	for (i = 0; i < NOSHM; i++) {
		if (p->shms[i] == 0) {
			slot = i;
			break;
		}
	}
	if (slot < 0) { // process already has NOSHM regions mapped
		release(&shmtable.lock);
		return 0;
	}

	//claim a free entry and a zeroed page
	if (r == 0) {
		for (i = 0; i < SHM_MAXNUM; i++) {
			if (shmtable.regions[i].refcnt == 0) {
				r = &shmtable.regions[i];
				break;
			}
		}
		if (r == 0) { //global table is full
			release(&shmtable.lock);
			return 0;
		}
		r->page = kalloc();
		if (r->page == 0) { // out of memory
			release(&shmtable.lock);
			return 0;
		}
		memset(r->page, 0, PGSIZE);
		safestrcpy(r->name, name, SHM_NAMELEN);
		created = 1;
	}

	//map the page into the process (readable, writable, user)
	if (mappages(p->pagetable, SHM_VA(slot), PGSIZE, (uint64)r->page, PTE_R | PTE_W | PTE_U) < 0) {
		if (created) { // undo step 4 so nothing leaks
			kfree(r->page);
			memset(r, 0, sizeof(*r));
		}
		release(&shmtable.lock);
		return 0;
	}

	r->refcnt++;
	p->shms[slot] = r;
	release(&shmtable.lock);
	return SHM_VA(slot);
}

//unmap the region called name from the calling process
//returns 0 on success, -1 if this process doesn't have it mapped.
int
shmrem(char *name)
{
	struct proc *p = myproc();

	acquire(&shmtable.lock);
	for (int i = 0; i < NOSHM; i++) {
		if (p->shms[i] != 0 && strncmp(p->shms[i]->name, name, SHM_NAMELEN) == 0) {
			shmunmapslot(p, p->pagetable, i);
			release(&shmtable.lock);
			return 0;
		}
	}
	release(&shmtable.lock);
	return -1;
}

// unmap every region of process p from page table pt
////called from exit() and exec() (with the old page table), so a page table is never freed while a shared page is still mapped in it
void
shmcleanup(struct proc *p, pagetable_t pt)
{
	acquire(&shmtable.lock);
	for (int i = 0; i < NOSHM; i++) {
		if (p->shms[i] != 0) shmunmapslot(p, pt, i);
	}
	release(&shmtable.lock);
}
//level2
int
shmfork(struct proc *parent, struct proc *child)
{
	acquire(&shmtable.lock);
	for (int i = 0; i < NOSHM; i++) {
		struct shmregion *r = parent->shms[i];
		if (r == 0){
			continue;
		}
		if (mappages(child->pagetable, SHM_VA(i), PGSIZE, (uint64)r->page, PTE_R | PTE_W | PTE_U) < 0) {
			release(&shmtable.lock);
			shmcleanup(child, child->pagetable);
			return -1;
		}
		r->refcnt++;
		child->shms[i] = r;
	}
	release(&shmtable.lock);
	return 0;
}