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

extern struct proc proc[NPROC];

uint64
sys_prio_set(void){
	int pid = 0 ; //variable to store the process id
	int priority_num = 0; //variable to store the priority number
	struct proc *p; //pointer for the process table

	argint(0, &pid); //reading the 1st argument for the process id
	argint(1, &priority_num); //reading the 2nd argument for the priority 

	for( p = proc; p < &proc[NPROC]; p++){ //iterating thru the process table to find the process
		acquire(&p->lock); //locking the process
		if(p->pid == pid){  
			p->priority = priority_num; //make the process priority equal to the priority from the arg
			release(&p->lock);
			return 0;
		}
		release(&p->lock);  
	}
	return -1; // return -1 if process wasnt found
}
