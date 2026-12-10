#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"


int main(void){
    //int pid = getpid(); //getting the parent process id
    

    //testing to see when a thread blocks and eventually wakes up, it gets repromoted tot he ighest HFS proiority 
    int child1 = fork(); //this one is boudnded by cpu
    if(child1 == 0){
        while(1){

        }
    }


    int child2 = fork(); //this thread is the one that is in a sleeping state and then it wakes up 
    if(child2 == 0) {
        sleep(5); // child2 gets re-promoted to be the highest HFS priority
        sleep(5); // did this again to double check that child2 is at the highest HFS prioirty
        exit(0);
    }
    int finished_first = wait(0); //getting the child that finsihed first 
    if(finished_first == child2){
        printf("passed, the child that was woken up and exited got repromoted to being the highest\n");
    } else {
        printf("failed, repromotion failed for the sleeping child\n");
    
    }

    kill(child1);
    wait(0);
    

    printf("---------------------------------------\n");


    //testing the round robin at HFS_PRIO_MAX
    // int the proj spec: Whenever a thread executes for a tick, it is demoted by a priority.
    // If a thread has been demoted HFS_PRIO_MAX times, it will be demoted no further, and will be scheduled round-robin with other threads at the same priority
    int one = fork();
    if(one == 0 ){
        while(1){

        }
    }

    int two = fork();
    if(two == 0 ){
        while(1){

        }
    }

    int three = fork();
    if(three == 0 ){
        while(1){

        }
    }

    int four = fork();
    if(four == 0 ){
        while(1){

        }
    }
    sleep(15); //leeting all four child demote adn do the round robin 


    int done1 = kill(one);
    int done2 = kill(two);
    int done3 = kill(three);
    int done4 = kill(four);
    wait(0);
    wait(0);
    wait(0);
    wait(0);

    if(done1 == 0 && done2 == 0 && done3 == 0 && done4 == 0){
        printf("passed, the round robin testing ");
    } else {
        printf("failed, didn't pass the round robin");
    }

    printf("---------------------------------------\n");

    int child3 = fork(); //testing if the HFS priority will go over the max
    if(child3 == 0){
        while(1){

        }
    }

    sleep(15);
    int done = kill(child3);
    wait(0);

    if(done == 0){
        printf("passed, child ran and cleaned up\n");
    } else {
        printf("failed, could not kill child properly\n");
    }

    printf("---------------------------------------\n");

    int hfs = fork(); // reating  child process
    if(hfs == 0){
        while(1){ //run an infinite loop to stay in HFS and use up CPU time 

        }
    }

    int child = fork();  //creating a second child 
    if(child == 0){
        sleep(10); //gong to sleep for 10 timer ticks 
        exit(0); //after waking up exits 
    }

    sleep(3); // giving the hfs time to run and demote and aprent waits for 3 ticks 
    int set = prio_set(child, 7); //this changes the scheduling from hfs to fp making th epriroity 7

    if(set == 0){
        printf("passed, changed the process from hfs to fp and also the priority to 7\n");
    } else {
        printf("failed, could not move the process type \n");
    }
    
    int first5 = wait(0); //parent is waiting for chilf to exit

    if(set == 0 && first5 == child){ //child should be the first one to finish since hfs is infinite
        printf("passed, exited success\n");
    } else {
        printf("failed, could ot exit\n");
    }

    kill(hfs); //cleaninign up the hfs
    wait(0);


    exit(0);

}