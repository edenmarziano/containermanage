#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

int
main(void)
{
    int pid = getpid();
    prio_set(pid,0);
    printf("parent pid: %d\n", pid);
    int child1 = fork(); //creating a child process 
    if(child1 == 0){ 
        while(1){ //running the child process 
            
        }
    }
    int child2 = fork(); //making the second child process
    if(child2 == 0){
        while(1){ //running the second child process 
           
        }
    }
    int result_child1 = prio_set(child1, 6); //chaning the priorities 
    int result_child2 = prio_set(child2, 4);
    printf("child1 pid: %d, priority change: %d\n", child1, result_child1);
    printf("child2 pid: %d, priority change: %d\n", child2, result_child2);

    if(result_child1 == 0 && result_child2 == 0){
        printf("sucess was able to change the priorities \n");
    } else {
        printf("failed coudn't change the priorities\n");
    }

    int result_child3 = prio_set(child1, 7); //testing to see if changing again works 
    printf("child1 pid: %d, priority change AGAIN to 7: %d\n", child1, result_child3);
    if(result_child3 == 0){
        printf("sucess was able to change the priorities \n");
    } else {
        printf("failed coudn't change the priorities\n");
    }

    int  child3 = fork(); //tetsing for a child process that is sleeping 
    if(child3 == 0){ 
        sleep(100);
        exit(0);
    }
    sleep(10);
    int result4 = prio_set(child3, 4);
    printf("priority change of child process that is sleeping: %d\n", result4);
    if(result4 == 0){
        printf("sucess was able to change the  sleeping child priorities \n");
    } else {
        printf("failed coudn't change the priorities\n");
    }

    int child4 = fork(); //testing processes with the same priorities 
    if(child4 == 0) {
        exit(0);
    }
    int child5 = fork();
    if(child5 == 0){
        exit(0);
    }
    int result5 = prio_set(child4, 4);
    int result6 = prio_set(child5, 4);
    printf("child4 priority change: %d\n", result5);
    printf("child5 priority change: %d\n", result6);

    int child6 = fork();//testing for highest priority
    if(child6 == 0) {
        exit(0);
    }
    int child7 = fork();
    if(child7 == 0){
        exit(0);
    }
    int result7 = prio_set(child6, 7);
    int result8 = prio_set(child7, 4);
    printf("child6 priority : %d\n", result7);
    printf("child7 priority : %d\n", result8);


    kill(child1); //killing hte child processes 
    kill(child2);
    kill(child3);
    kill(child4);
    kill(child5);
    kill(child6);
    kill(child7);

    wait(0);
    wait(0);
    wait(0);
    wait(0);
    wait(0);
    wait(0);
    wait(0);

    exit(0);


}