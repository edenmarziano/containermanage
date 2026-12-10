
#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"
#include "kernel/param.h"

int
main(void)
{
    int result = prio_set(-1, 2); //testing invalid negative pid
    if(result == -1){
        printf("passed it rejected the negative pid\n");
    } else {
        printf("failed it went thru with negative pid\n");
    }

    result = prio_set(0, 2); //testing if pid is 0
    if(result == -1){
        printf("passed rejected when pid is 0\n");
    } else {
        printf("failed it went trhu with 0 as pid\n");
    }

    //testing for invalid pids
    result = prio_set(9999, 2);
    if(result == -1){
        printf("passed it erejected the invlaid pid\n");
    } else {
        printf("failed it used the invalid pid\n");
    }

    result = prio_set(getpid(), 2); // test to see if it can set the priority
    if(result == 0){
        printf("passed can set the priority\n");
    } else {
        printf("failed cant set priority\n");
    }

    result = prio_set(getpid(), -1); //testing for negative priority number 
    if(result == -1){
        printf("passed it rejected the negative priority numb\n");
    } else {
        printf("faield it went thru with the negative number\n");
    }

    result = prio_set(getpid(), SCHED_PRIO_MAX + 1); //testing for if the priority is greater than the SCHED_PRIO_MAX
    if(result == -1){
        printf("passed it rejected the number > the max numb\n");
    } else {
        printf("faield it went thru with the number > the max\n");
    }

    // tetsing for if the child is getting a higher priority number than the parent 
    int child_pid = fork(); // creating a child process 
    if(child_pid == 0){ 
        while(1){

        }
    } else if(child_pid > 0){ // checking if its parent process 
        result = prio_set(child_pid, 0); // testing to see if the parent process would give child the higher prio numb

        if(result == -1){
            printf("passed it didnt give higher priority num to child\n");
        } else {
            printf("failed it gave a higher number\n");
        }
        kill(child_pid); // killing th shild process 
        wait(0); // waiting for child to fiish
    }
    else {
        printf("failed couldn't fork\n");
    }
    //testing if ny making a new child process it changes the parent's priority number 
    int child2_pid = fork(); //creating child process
    int parent_pid = getpid();
    if(child2_pid == 0){  //cheking fi chidl process 
        result = prio_set(parent_pid, 1); // testing to see if the child can change the parnet priority 

        if(result == -1){
            printf("passed child process can't change the priority\n");
        } else {
            printf("failed, child changed the priority number\n");
        }
        exit(0); //finsihed with child process 
    } else if (child2_pid > 0){ //else checking if this is parent porces
        wait(0); //waiting for child to finish
    } else {
        printf("failed can't fork\n");
    }
    exit(0);
}
