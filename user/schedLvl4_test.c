#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

void running(int ticks){  //function that allows us to keep the process running on the CPU for a set number of ticks
    int start_tick = uptime(); //storing the tick count from the kernel
    int end_tick = start_tick + ticks; //calculating the end of the tick count given the parameter of ticks
    while(uptime() < end_tick){ //a whilel loop to keep spinning the clock til it reaches the end tick
        //uptime returns the number of timer ticks count
    }
}

int
main(void)
{
	printf("testingt to see which process runs first \n");
	int p1[2];
	pipe(p1); //a pipe so that the child process could tell the their parent process 

  	int hfs_child = fork(); //creating a hfs child proces 
  	if(hfs_child == 0){
    	close(p1[0]); //closing since the child only writes not read
    	sleep(2); //making the process sleep so that it can wakeup as the same time as the fp process to test properly
    	int start = uptime(); //saving the tick for when the process starts running
    	int end = start + 10; // target tick after 10 ticks

    	while(uptime() < end){
        	

    	}


    	int process = 1; //variable to store which process type 1 means its hfs
    	write(p1[1], &process, sizeof(int)); //writing the id to the parent
    	write(p1[1], &start, sizeof(int)); //writing the start tick to the parent 
    	close(p1[1]); //closing since down with writing
    	exit(0);
  	}

  	int fp_child = fork(); //creating a fp child ropcess
  	if(fp_child == 0){ //using the same steps as before when doing hfs 
    	close(p1[0]); //closing since the child only writes not read
    	sleep(2); //making the process sleep so that it can wakeup as the same time as the hfs process to test properly
    	int start = uptime(); //saving the tick for when the process starts running
    	int end = start + 10; // target tick after 10 ticks

    	while(uptime() < end){


    	}

    	int tag = 2; //variable to store which process type 2 means its fp
    	write(p1[1], &tag, sizeof(int)); //writing the id to the parent
    	write(p1[1], &start, sizeof(int)); //writing the start tick to the parent 
    	close(p1[1]); //closing since down with writing
    	exit(0);
  	}

  	prio_set(fp_child, 15); //testing with the lowest number to check properly
  	wait(0); //waiting for both child processes to finish
  	wait(0);
  	close(p1[1]); //closing write end of pipe befor the parent can read 

	//variables to store the id and start ticks for the processes
  	int process1 = 0; //this one is for the process that finished first 
	int start1 = 0;
  	int process2 = 0;  //this one is for the process that finsihed second 
	int start2 = 0;


  	read(p1[0], &process1, sizeof(int)); //reading the first int to save to the process1 so that it would tell u which process finished first 
  	read(p1[0], &start1, sizeof(int)); //reading the second integer whcich tells when process one started 

  	read(p1[0], &process2, sizeof(int)); //reading the third int to save to the process2 so that it would tell u which process finished escond 
  	read(p1[0], &start2, sizeof(int)); //reading the fourth integer whcich tells when process two started 
  	close(p1[0]); //closing since done reading

  	printf("first process finished: process %d, tick %d\n", process1, start1);
  	printf("second process finished: process %d, tick %d\n", process2, start2);

  	if(process1 == 2 && process2 == 1 && start1 <= start2){
    	printf("passed fp ran before hfs\n");
  	} else {
    	printf("test failed hfs ran before fp\n");
  	}

    printf("-----------------------------------------\n");

    printf("testing how fp will order the priorities\n");
    prio_set(getpid(), 0); //setting the parent priority to 0

    int p2[2];
    pipe(p2); //pipe to record which child runs first second and third 
    int child1 = fork(); //ccreating a child fp child
    if(child1 == 0){
        close(p2[0]);
        int priority1 = 5; //setting the proiirty to be 5 
        write(p2[1], &priority1, sizeof(int)); 
        close(p2[1]);
        exit(0);
    }
    prio_set(child1, 5);

    int child2 = fork();
    if(child2 == 0){
        close(p2[0]);
        int priority2 = 1; //setting the proiirty to be 1 
        write(p2[1], &priority2, sizeof(int)); 
        close(p2[1]);
        exit(0);
    }
    prio_set(child2, 1);

    int child3 = fork();
    if(child3 == 0){
        close(p2[0]);
        int priority3 = 3; //setting the proiirty to be 3 
        write(p2[1], &priority3, sizeof(int)); 
        close(p2[1]);
        exit(0);
    }
    prio_set(child3, 3);

    wait(0); //parent is waiting and the scheduler picks which process is higher 
    wait(0);
    wait(0);
    close(p2[1]);

    int first = 0;
    int second = 0; 
    int third = 0;


    read(p2[0], &first, sizeof(int));
    read(p2[0], &second, sizeof(int));
    read(p2[0], &third, sizeof(int));
    close(p2[0]);

    printf("order: %d, %d, %d\n", first, second, third);
    if(first == 1 && second == 3 && third == 5){
        printf("passed fp queued the procesd the priorities in right order \n\n");
    } else {
        printf("failed fp did not process the priorities right\n\n");
    }

    printf("-----------------------------------------\n");

    printf("testing if high priority is interrupting a low priority \n");
    prio_set(getpid(), 0); //setting priority to 0 so that child wait until parent is done

    int p3[2];
    pipe(p3); //a pipe that holds the order  

    int prio1 = fork(); //low priority created 
    if(prio1 == 0){
        close(p3[0]); //close read end of the pipes icne not using
        int run = 1;


        write(p3[1], &run, sizeof(int)); //process started running 
        int end1 = uptime() + 20; // target tick after 20 ticks

        while(uptime() < end1){


        }
        run = 3;
        write(p3[1], &run, sizeof(int));  //writign 3 to parent to say that child finished
        close(p3[1]);
        exit(0);
    }
    prio_set(prio1, 14);

    sleep(4); // allows prio1 to start running first


    int prio2 = fork(); //high prioirty created 
    if(prio2 == 0){
        close(p3[0]);
        int end2 = uptime() + 6; // target tick after 6 ticks
        while(uptime() < end2){

        }
        int run2 = 2;
        write(p3[1], &run2, sizeof(int)); 
        close(p3[1]);
        exit(0);
    }
    prio_set(prio2, 1);

    wait(0);
    wait(0);
    close(p3[1]);

    int f = 0; 
    int s = 0; 
    int t = 0;
    read(p3[0], &f, sizeof(int));
    read(p3[0], &s, sizeof(int));
    read(p3[0], &t, sizeof(int));
    close(p3[0]);

    if(f == 1 && s == 2 && t == 3){
        printf("passed high priority interrupted low priority\n\n");
    } else {
        printf("failed high did not intterupt low \n");
    }


    printf("-----------------------------------------\n");

    printf("chceking the round robin when prioirty equal the same \n");
    prio_set(getpid(), 0); 

    int p4[2];
    pipe(p4); //a pipe that will send the child ids to the parent 

    int c1 = fork(); //creating the first child process
    if(c1 == 0){
        close(p4[0]); //closing the read end since needs to write 
        int childId = 1; //setting the childID to 1
        int begin = uptime(); //current tick for process
        int count = 0; //counter for the number of ticks happen 
        while(count < 3){ //looping until the child does 3 timer ticks 
            int n = uptime(); // varibale to get the number of ticks 
            if(n != begin){ 
                begin = n; //updating the begin tick count to be the new tick count
                write(p4[1], &childId, sizeof(int)); // writing 1 to the parent to show that child process happend during this tick
                 count++; //increemting the tick count
            }
        }
        close(p4[1]); //closing since done
        exit(0);
    }
    prio_set(c1, 8); //setting the priority for child one to be 8

    int c2 = fork(); //creating the second child process 
    if(c2 == 0){ 
        close(p4[0]); //closing the read end since needs to write
        int child2Id = 2; //setting the childID to 2 and follwing same format at child 1
        int begin2 = uptime();
        int count = 0;
        while(count < 3){
            int now = uptime();
            if(now != begin2){
                begin2 = now;
                write(p4[1], &child2Id, sizeof(int));
                count++;
            }
        }
        close(p4[1]);
        exit(0);
    }
    prio_set(c2, 8); //setting the priority to 8 as well to see if the test appses or fails 

    wait(0); //parent waiting for first child to finish 
    wait(0); //parent waiting for seocnd child to finish 
    close(p4[1]);

    
    int ticks_order[6]; //array to store the ticks from child 1 and 2
    for(int i = 0; i < 6; i++){ // iterating thru to read the 6 integers from the pipe
        read(p4[0], &ticks_order[i], sizeof(int)); //reading the child ID in the order 
    }
    close(p4[0]); //closing since they have been read

    printf("turn order: %d %d %d %d %d %d\n", ticks_order[0], ticks_order[1], ticks_order[2], ticks_order[3], ticks_order[4], ticks_order[5]); //printitng the order the children ran 

    // If round-robin works, the first 4 turns alternate (e.g., 1 2 1 2) instead of 1 1 1 2
    if(ticks_order[0] != ticks_order[1] && ticks_order[1] != ticks_order[2] && ticks_order[2] != ticks_order[3]){ //checking to see if the first four integers were in a pattern in order to show that they went back and forth 
        printf("passed the round robin test with same priority\n");
    } else {
        printf("failed they did not alternate when they have the same prioirty\n");
    }

    printf("-----------------------------------------\n");


    printf("testing edges cases \n");

    int value1 = prio_set(getpid(), -1); //testing if the function accepts the negative priority
    if(value1 == -1) { 
        printf("passed, the negative value was rejected\n");
    } else {
        printf("failed, the negative value was set\n");
    }

    int value2 = prio_set(9999, 5); //testing for a value that doesn't exist
    if(value2 == - 1){
        printf("passed, it rejected the value that doesn't exist\n");
    } else {
        printf("failed, the nonexistent value was set\n");
    }

    int value3 = prio_set(getpid(), 16); // testing a value thats abouve the max 
    if(value3 == -1){
        printf("passed, it rejected the priority thats above the the max\n");
    } else {
        printf("failed, it accepted a priority number that was above the max limit\n");
    }

    int value5 = prio_set(2, 6);
    if(value5 == -1){
        printf("passed, rejected the changing the parent processes priority\n");
    } else {
        printf("failed, it accepted the cnages of the parrent process priority\n");
    }

    int child = fork(); //tetsing if setting the prirotiy rowks for a child proces 
    if(child == 0){
        exit(0);
    }
    int value4 = prio_set(child, 8);
    if(value4 == 0){
        printf("passed, succesfull set the child priority\n");
    } else {
        printf("failed, couldn't set the child priority\n");
    }

    wait(0); //waiting so child and finish before exit 


    printf("-----------------------------------------\n");

    exit(0);
}