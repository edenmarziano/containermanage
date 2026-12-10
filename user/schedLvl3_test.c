#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"



int main(void){

    //testing for
    int pid = getpid();
    printf("parent pid: %d\n", pid);

    int child1 = fork(); //creating first child process 
    if(child1 == 0){ // 
        while(1) { // whenever a thread executes for a tick it is demoted by a priority 
                    // so keeping the child to be run in a while loop to take up timer ticker 
        } 
    }

    int child2 = fork(); // creating a child process that is sleeping 
    if(child2 == 0){ //testing for whena thread blocks and eventually wakes up, it is repromoted to the highest 
        sleep(10); // child is in sleeping state and then wakes up when it gets to the highest priority in HFS 
        exit(0);
    }

    printf("child1 pid: %d, child2 pid: %d\n", child1, child2);
    int finished_child = wait(0); //waiting for whichever child finishes first
    if(finished_child == child2){
        printf("passed, child 2 was prioritizde before child 1\n");
    } else {
        printf("failed, child 1 was prioritized instead of child 2\n");
    }
    kill(child1); // stopping the first child process
    wait(0);

    printf("___________________________\n");

   // testing processes with the same HFS priorit
    int child3 = fork(); 
    if(child3 == 0 ){ //using same structure as test case before 
        while(1){

        }
    }
    int child4 = fork();

    if(child4 == 0){
        while(1){

        }
    }

    printf("making sure they have same pid: child3 pid: %d and child4 pid: %d\n", child3, child4);
    sleep(10); // makeing the child proesses to sleep in order for HFS to demote and test the round -robin functionality 
    int stop_child3 = kill(child3); //stopping both children after doing rund robin 
    int stop_child4 = kill(child4);

    wait(0);
    wait(0);

    if(stop_child3 == 0 && stop_child4 == 0){
        printf("passed, round robin functionality works\n");
    } else {
        printf("failed, HFS same priority was not successful\n");
    }

    printf("___________________________\n");

    int child5 = fork(); //testing for the FP thread to run before any HFS thread
    if(child5 == 0){
        sleep(10); //sleeping for 10 ticks so that child5 would wake up highest in HFS prioirty
        printf(" HFS child ran\n");
        exit(0); 
    }

    int child6 = fork(); //creating a FP queue child 
    if(child6 == 0){
        sleep(9); //sleeping for 10 ticks so that child would wak up at same time 
        exit(0);
    }
    
    prio_set(child6, 7); //setting child6 FP prioirty to be lower 
    int child = wait(0); //gets the first child that is finsihed
    if(child == child6){ //check to make sure the FP child id is the first child that finsihed first 
        printf("passed, FP process ran before the HFS ran");
    } else {
        printf("failed, HFS ran before the FP process");
    }

    wait(0); //waiting for the second child to finsh



}