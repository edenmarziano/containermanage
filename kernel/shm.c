// shared memory: named 4096-byte pages that processes can share
// the pages go at fixed addresses way above the heap so sbrk() never touches them

#include "types.h"
#include "param.h"
#include "memlayout.h"
#include "riscv.h"
#include "spinlock.h"
#include "proc.h"
#include "defs.h"

// level 0: system calls and tracking

// user address of shared memory slot number slot (0 to NOSHM-1)
// the slots are the pages right below the trapframe, with one empty page in between
#define SHM_VA(slot) (TRAPFRAME - (NOSHM + 1) * PGSIZE + (uint64)(slot) * PGSIZE)

// permissions for a shared page: readable, writable, and usable by user code
#define SHM_PERMISSIONS (PTE_R | PTE_W | PTE_U)

// one shared memory region
// each process keeps the regions it has mapped in p->shms[NOSHM]
// and slot i points to the region mapped at SHM_VA(i)
struct shmregion {
	char  name[SHM_NAMELEN]; // name used to find the region
	int   refcnt;            // how many processes have it mapped, 0 means this entry is unused
	char *page;              // the physical page that gets shared
};

// table of every shared memory region in the system
static struct {
	struct spinlock  lock; // protects regions[] and every process's shms[]
	struct shmregion regions[SHM_MAXNUM];
} shmtable;

void
shminit(void)
{
	initlock(&shmtable.lock, "shmtable");
}

// copy the name the user passed into name_buffer
// returns -1 if the name is NULL, a bad pointer, empty, or too long
static int
argshmname(char *name_buffer)
{
	uint64 name_address;

	argaddr(0, &name_address);
	if (name_address == 0) {
		return -1; // NULL name
	}
	if (argstr(0, name_buffer, SHM_NAMELEN) < 0) {
		return -1; // bad pointer, or no '\0' within SHM_NAMELEN bytes (too long)
	}
	if (name_buffer[0] == '\0') {
		return -1; // empty name ""
	}
	return 0;
}

// char *shm_get(char *name)
uint64
sys_shm_get(void)
{
	char name[SHM_NAMELEN];

	if (argshmname(name) < 0) {
		return 0; // the user gets NULL
	}
	return shmget(name);
}

// int shm_rem(char *name)
uint64
sys_shm_rem(void)
{
	char name[SHM_NAMELEN];

	if (argshmname(name) < 0) {
		return -1;
	}
	return shmrem(name);
}

// level 1: mapping and sharing pages

// free the region's page and mark its table entry as unused
// shmtable.lock has to be held
static void
shmfree(struct shmregion *region)
{
	kfree(region->page);
	region->page    = 0;
	region->refcnt  = 0;
	region->name[0] = '\0';
}

// take one slot away from a process: unmap the page and drop one reference
// the last process to unmap a region frees its page
// shmtable.lock has to be held
static void
shmunmapslot(struct proc *process, pagetable_t pagetable, int slot)
{
	struct shmregion *region = process->shms[slot];

	uvmunmap(pagetable, SHM_VA(slot), 1, 0); // 0 = don't free the page here, other processes might still use it
	process->shms[slot] = 0;
	region->refcnt      = region->refcnt - 1;
	if (region->refcnt == 0) {
		shmfree(region);
	}
}

// map the region called name into the calling process
// returns the user address of the page, or 0 if anything goes wrong
uint64
shmget(char *name)
{
	struct proc      *process = myproc();
	struct shmregion *region  = 0;
	int               slot    = -1;
	int               created = 0; // 1 if this call made the region

	acquire(&shmtable.lock);

	// 1. look for a region that already has this name
	for (int index = 0; index < SHM_MAXNUM; index++) {
		struct shmregion *candidate = &shmtable.regions[index];
		if (candidate->refcnt > 0 && strncmp(candidate->name, name, SHM_NAMELEN) == 0) {
			region = candidate;
			break;
		}
	}

	// 2. if this process already has it mapped, give back the same address
	if (region != 0) {
		for (int index = 0; index < NOSHM; index++) {
			if (process->shms[index] == region) {
				release(&shmtable.lock);
				return SHM_VA(index);
			}
		}
	}

	// 3. find an empty slot in this process
	for (int index = 0; index < NOSHM; index++) {
		if (process->shms[index] == 0) {
			slot = index;
			break;
		}
	}
	if (slot == -1) {
		release(&shmtable.lock);
		return 0; // this process already has NOSHM regions mapped
	}

	// 4. new name: grab an unused table entry and a new zeroed page
	if (region == 0) {
		for (int index = 0; index < SHM_MAXNUM; index++) {
			if (shmtable.regions[index].refcnt == 0) {
				region = &shmtable.regions[index];
				break;
			}
		}
		if (region == 0) {
			release(&shmtable.lock);
			return 0; // the table is full
		}
		region->page = kalloc();
		if (region->page == 0) {
			release(&shmtable.lock);
			return 0; // out of memory
		}
		memset(region->page, 0, PGSIZE); // don't let the user see old data
		safestrcpy(region->name, name, SHM_NAMELEN);
		created = 1;
	}

	// 5. map the page into this process's page table at the slot's address
	if (mappages(process->pagetable, SHM_VA(slot), PGSIZE, (uint64)region->page, SHM_PERMISSIONS) < 0) {
		if (created) {
			shmfree(region); // undo step 4 so nothing leaks
		}
		release(&shmtable.lock);
		return 0;
	}

	// 6. save the mapping and count this process as a user of the region
	region->refcnt      = region->refcnt + 1;
	process->shms[slot] = region;
	release(&shmtable.lock);
	return SHM_VA(slot);
}

// unmap the region called name from the calling process
// returns 0 if it worked, or -1 if this process doesn't have it mapped
int
shmrem(char *name)
{
	struct proc *process = myproc();

	acquire(&shmtable.lock);
	for (int slot = 0; slot < NOSHM; slot++) {
		struct shmregion *region = process->shms[slot];
		if (region != 0 && strncmp(region->name, name, SHM_NAMELEN) == 0) {
			shmunmapslot(process, process->pagetable, slot);
			release(&shmtable.lock);
			return 0;
		}
	}
	release(&shmtable.lock);
	return -1;
}

// unmap every region the process still has from the given page table
// exit() and exec() call this since xv6 panics if it frees a page table
// that still has a shared page mapped in it
void
shmcleanup(struct proc *process, pagetable_t pagetable)
{
	acquire(&shmtable.lock);
	for (int slot = 0; slot < NOSHM; slot++) {
		if (process->shms[slot] != 0) {
			shmunmapslot(process, pagetable, slot);
		}
	}
	release(&shmtable.lock);
}

// level 2: keeping regions across fork

// fork() calls this to give the child every region the parent has, at the same addresses
// fork() only copies the heap (0 to p->sz) so shared pages never get copied,
// the child just maps the same physical pages instead
// returns -1 (after unmapping what the child already got) if a mapping fails
int
shmfork(struct proc *parent, struct proc *child)
{
	acquire(&shmtable.lock);
	for (int slot = 0; slot < NOSHM; slot++) {
		struct shmregion *region = parent->shms[slot];
		if (region == 0) {
			continue; // parent has nothing in this slot
		}
		if (mappages(child->pagetable, SHM_VA(slot), PGSIZE, (uint64)region->page, SHM_PERMISSIONS) < 0) {
			release(&shmtable.lock);
			shmcleanup(child, child->pagetable);
			return -1;
		}
		region->refcnt    = region->refcnt + 1;
		child->shms[slot] = region;
	}
	release(&shmtable.lock);
	return 0;
}
