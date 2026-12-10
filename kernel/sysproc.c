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


extern struct proc proc[NPROC];

uint64
sys_prio_set(void){
	//level 0 variables 
	int pid = 0 ; //variable to store the process id
	int priority_num = 0; //variable to store the priority number
	struct proc *p; //pointer for the process table
	
	//level 1 variables 
	struct proc *current_process = myproc(); // a pointer to the current process 
	struct proc *found = 0; //a pointer to store the address if the process is found in the table

	argint(0, &pid); //reading the 1st argument for the process id and storing
	argint(1, &priority_num); //reading the 2nd argument for the priority number and storing 
	
	//level 1 edge checks 
	if(priority_num < 0){ //sanity check to check if the priority number is negative (lvl1)
		return -1; // return -1 bc process id should be positive 
	} 
	if(pid <= 0){ //sanity check for if the pid is 0 (lvl1) 
		return -1; // return -1 bc process id should be positive and not 0
	}
	if(priority_num > SCHED_PRIO_MAX){ //sanity check to check if the priority num is > than the max (lvl1)
		return -1; // return -1 bc the priority is not in the range 
	}

	acquire(&wait_lock); //locking the process 
	for( p = proc; p < &proc[NPROC]; p++){ //iterating thru the process table to find the process
		acquire(&p->lock); //locking the process before looking at its info
		if(p->pid == pid && p->state != UNUSED && p->state != ZOMBIE){  // added the check of whether the process state is in use and not unused or zombie (lvl 1)
			//p->priority = priority_num; //make the process priority equal to the priority from the arg level 0
			found = p; // saving the process address
			release(&p->lock); //releasing cuz done with looking at info
			//return 0;
			break; 
		}
		release(&p->lock); //releasing th lock from before cuz the proces wasnt found 
	}
	if(found == 0){ // making sure that if the for loop didnt find the process it would returen -1 to tell taht it failed lvl1
		release(&wait_lock); // releasing the wait lock from before the for loop
		return -1;
	} 

	//level 1 code
	struct proc *process_pointer = found; 
	int change_priority = 0; 
	//acquire(&wait_lock);
	while(process_pointer != 0){ // looping unitl we find the process 
		if(process_pointer == current_process){ //checking if the process we stores is the smaae process thats being called in prio_set()
			change_priority= 1; //change the priority 
			break; // breaking from the while since we found and changed 
		}
		process_pointer = process_pointer->parent; 
	}
	if(change_priority == 0){ // this means that we never found the process
		release(&wait_lock); // releasing the lock from before the loop
		return -1;
	}
	acquire(&current_process->lock); // locking to access the info safe
	int current_priority = current_process->priority; //storing the priority of the process being called 
	release(&current_process->lock); //realesing the lock since done

	if(priority_num < current_priority){ //smaller num r higher priority
		release(&wait_lock);
		return -1;
	}

    //level 2 code
	//acquire(&found->lock); //locking beofre chaning priorirty 
	//int remove_queue = fp_dequeue(found); //removing a process from the old queue if it was there before in queue (level 2)
	acquire(&found->lock); 
	if(found->fp_hfs == 1){ 
		fp_dequeue(found);
	} else {
		hfs_dequeue(found);
	}
	found->fp_hfs = 1; //changing the rpocess 
	found->priority = priority_num; //updating the prioirty
	if(found->state == RUNNABLE) {
		fp_enqueue(found);
	}
	/*if(remove_queue == 1){ 
		fp_enqueue(found); //adding it to the new queue if it was previously queued
	}*/
	release(&found->lock); //releasing the lock since done updating

	release(&wait_lock); //releasing the wait lock since done with parent pointer 
	return 0;	//re turin 0 since it was successful	
}

