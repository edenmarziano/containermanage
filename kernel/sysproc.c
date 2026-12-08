#include "types.h"
#include "riscv.h"
#include "defs.h"
#include "param.h"
#include "memlayout.h"
#include "spinlock.h"
#include "proc.h"

uint64
sys_exit(void)
{
	int n;
	argint(0, &n);
	exit(n);
	return 0; // not reached
}

uint64
sys_getpid(void)
{
	return myproc()->pid;
}

uint64
sys_fork(void)
{
	return fork();
}

uint64
sys_wait(void)
{
	uint64 p;
	argaddr(0, &p);
	return wait(p);
}

uint64
sys_sbrk(void)
{
	uint64 addr;
	int    n;

	argint(0, &n);
	addr = myproc()->sz;
	if (growproc(n) < 0) return -1;
	return addr;
}

uint64
sys_sleep(void)
{
	int  n;
	uint ticks0;

	argint(0, &n);
	if (n < 0) n = 0;
	acquire(&tickslock);
	ticks0 = ticks;
	while (ticks - ticks0 < n) {
		if (killed(myproc())) {
			release(&tickslock);
			return -1;
		}
		sleep(&ticks, &tickslock);
	}
	release(&tickslock);
	return 0;
}

uint64
sys_kill(void)
{
	int pid;

	argint(0, &pid);
	return kill(pid);
}

// return how many clock tick interrupts have occurred
// since start.
uint64
sys_uptime(void)
{
	uint xticks;

	acquire(&tickslock);
	xticks = ticks;
	release(&tickslock);
	return xticks;
}




uint64
sys_cm_create_and_enter(void)
{
        return cm_create_and_enter();
}

uint64
sys_cm_maxproc(void)
{
        int nproc;

        argint(0, &nproc);
        return cm_maxproc(nproc);
}




uint64 sys_mutex_create(void) {
	char name[MUX_NAMELEN];
	uint64 addr; 

	argaddr(0, &addr);
	if (addr == 0) {
		return -1; 
	}
	if (argstr(0, name, MUX_NAMELEN) < 0 || name[0] == 0) {
		return -1; 
	}
	return muxcreate(name); 
}

uint64 sys_mutex_delete(void) {
	int id; 

	argint(0, &id);
	return muxdelete(id);
}

uint64 sys_mutex_lock(void){
	int id; 

	argint(0, &id);
	return muxlock(id);
}

uint64 sys_mutex_unlock(void) {
	int id; 

	argint(0, &id);
	return muxunlock(id); 
}

uint64 sys_cv_wait(void) {
	int id;

	argint(0, &id);
	return muxcvwait(id);
}

uint64 sys_cv_signal(void) {
	int id;

	argint(0, &id);
	return muxcvsignal(id); 
}

