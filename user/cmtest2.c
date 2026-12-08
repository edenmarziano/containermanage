#include "kernel/types.h"
#include "user/user.h"



int main(void)
{

    // enter a container and set limit to 2 

    if (cm_create_and_enter() != 0) {
        fprintf(2, "FAIL: could not enter container\n");
        exit(1);
    }

    if (cm_maxproc(2) != 0) {
        fprintf(2, "FAIL: could not set process limit\n");
        exit(1);
    }

    // opening pipe 
    int fd[2]; 
    if (pipe(fd) < 0) {
        fprintf(2, "FAIL: could not create pipe\n");
        exit(1);
    }


    int pid = fork();
    if(pid < 0)
    {
        printf("Failure ! fork failed");
        exit(1);
    }
    else if (pid == 0) 
    {   
        // child process 
       char byte; 
       close(fd[1]); // only reads from pipe 

        int pid3 = fork();
        if(pid3 == 0)
        {
            // unexpectedly created 3rd child process
            close(fd[0]); // only the inherited read end 
            exit(1); // should not have been created
            
        }
        if (pid3 > 0)
        {
            fprintf(2, "FAIL: child fork should have been blocked\n");
            wait(0);
        }


       int n = read(fd[0], &byte, 1);
       close(fd[0]);
        if (n == 0 && pid3 == -1)
        {
            exit(0); // read reached EOF
        } else 
        {
            exit(1); // read returned data or an error
        }
    }
    else{
        // parent process
        close(fd[0]);
        int pid2 = fork();
    
        if(pid2 == 0)
        {
            // unexpected 2nd child process
            close(fd[1]); // only the inherited write end 
            exit(1); // should not have been created
            
        }

        close(fd[1]); // close write end of pipe in parent

        if (pid2 > 0)
        {
            // reap both childern bfr exiting
            fprintf(2, "FAIL: second fork should have been blocked\n");
            wait(0);
            wait(0);
            exit(1); 

        }

        int status;
        if (wait(&status) != pid || status != 0) {
            fprintf(2, "FAIL: first child did not exit cleanly\n");
            exit(1);
        }

        printf("PASS: parent and child forks blocked at the process limit\n");


        //slot reuse check 
        int replacement = fork();

        if(replacement < 0)
        {
            fprintf(2, "FAIL: replacement fork failed\n");
            exit(1);
        }
        else if (replacement == 0)
        {
            // in replacement child process 
            exit(0);
        }
        else
        {
            // in parent process 
            if (wait(&status) != replacement || status != 0) {
                fprintf(2, "FAIL: replacement child did not exit cleanly\n");
                exit(1);
            }
            printf("PASS: replacement fork succeeded after a child exited\n");

        }

        exit(0);

    }


}