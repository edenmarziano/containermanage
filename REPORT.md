# xv6 Containers Final Report
Container Manager
Levels achieved 
Container Manager – Level 3. The dockv6 client sends a JSON configuration to cm. The manager validates the configuration and launches the requested init program with the configured filesystem root and process limit. 
Evaluation and Testing
For level 0, I ran dockv6 config.json | cm with valid configurations and reordered fields. Also tested missing fields, duplicate fields, and invalid process limits. As a result the manager successfully extracted init, fs, and nproc by name and rejected various invalid inputs.
For level 1, I ran cmtest1. Invalid root changes were rejected. Relative and absolute paths resolved inside the new root, repeated .. stayed within it, and a child inherited the restriction and could narrow its own root.
For level 2, I ran cmtest2 and cmtest2old.  This tested that parent and child forks were properly blocked at capacity. As well as making sure that a replacement fork succeeded after a child exited and was reaped. For the limit part the tests make sure that an already existing child shared the installed limit and a limit below the existing process count was not accepted. 
Lastly for level 3, I used dockv6 | cm to launch /cm3fork with /cm3root as its filesystem root. Ran it once with nproc: 1 and once with nproc: 2. The init program printed fork blocked at 1 and fork succeeded at 2. The init process itself occupied one slot in both runs.

In order to reproduce the level 3 test , I link cm3fork into /cm3root so cm can find it after switching filesystem roots, then run the same program with two process limits to verify that the configured limit controls whether it can fork.

mkdir /cm3root
ln /cm3fork /cm3root/cm3fork
echo { "init": "/cm3fork", "fs": "/cm3root", "nproc": 1 } > cm3one.json
echo { "init": "/cm3fork", "fs": "/cm3root", "nproc": 2 } > cm3two.json
dockv6 cm3one.json | cm
dockv6 cm3two.json | cm

Work Attributions
Level 0 — Sanaa Elattari. Implemented dockv6 and JSON parsing and validation in cm.
Level 1 — Sanaa Elattari. Implemented container entry and filesystem root restrictions and wrote cmtest1.
Level 2 — Sanaa Elattari. Implemented subtree process limits and wrote cmtest2 and cmtest2old.
Level 3 — Sanaa Elattari. Connected the configuration to container startup and tested process-limit enforcement with cm3fork.



Synchronization
Level Achieved - Level 3, Allocate and free mutexes, kernel structures to track mutexes, logic in kernel to block mutex that is already locked and wake a thread up that is blocked on that mutex (mutual exclusion), condition variables that inter-operate properly with mutexes, case where a process faults is handled (any mutexes held are released and no longer blocked on conditions)
Evaluation/ Testing- 
Level 0 - tested by forking processes to take mutexes and checking that mutexes are properly blocked and use mutual exclusion, tested mutex limits for specific process and whole system, tested that delete properly frees a slot for reuse, checked that a slot shared by two processes survives one process deleting it, tested that exec clears the mutexes 
Level 1- tested that lock and unlock succeed and that a mutex can be locked again after unlock, tested that cant unlock a mutex that nobody holds, tested mutual exclusion, tested all processes waiting for a mutex wakeup, tested that a process that does not hold a mutex cannot unlock it, tested that a child processes mutex lock does not return until a parent unlocks 
Level 2- tested that cv_wait fails without holding the mutex (including when another process owns it), tested that signalling with no waiters is harmless and leaves the mutex held, tested that cv_wait releases the mutex and does not return before the signal and returns holding the mutex, tested that three waiters on one condition all wakeup
Level 3- tested that a process that exits without unlocking does not leave the mutex locked, tested that a process that faults while holding two mutexes releases both, tested that a process already blocked on a mutex is woken when the holder faults, tested that a process killed while blocked in mutex_lock leaves the wait, tested that a process killed while blocked in cv_wait stops waiting, tested that a process killed after being signalled but while re-taking leaves the mutex unlocked, tested that killed processes dont leak mutex slots
Work Attributions-
Level 0, 1, 2, 3 - Eden Marziano

Shared Memory
Levels Achieved: Level 3. Processes create and share named 4096 byte pages with “shm_get(name)” and unmap them with “shm_rem(name)”. The kernel tracks up to “SHM_MAXNUM” (32) regions in the whole system and up to “NOSHM” (8) per process, each with a reference count. Shared pages are mapped at fixed addresses above the heap so they never overlap memory from sbrk. Regions are also kept across “fork” and released on “exit” and “exec”. A page is also freed only when the last process using it unmaps it or exits.

Evaluation and Testing:
All tests are in “user/shmtest.c”. Running “shmtest” runs every level. Each check prints “pass” or “FAIL” and the program ends with “ALL SHM TESTS PASSED” or the number of failed checks. Child processes report their results through their exit status and pipes are only used to control the order of steps between processes. 
For Level 0 I tested the system calls and the kernel’s tracking
test_basic: “shm_get” returns a zeroed page where all 4096 bytes can be written and read back, “shm_rem” returns 0, and removing it a second time returns -1
test_bad_args: null, empty, too long (16-character) and invalid pointer names are rejected by both calls, while the longest allowed name (15 characters) works
test_names: the same name twice in one process gives the same address and only needs one “shm_rem”, and different names give different pages
test_proc_limit: a process can map 8 regions at 8 different addresses, slots can be reused after removal
test_global_limit: four children fill all 32 regions, a new name then fails, an existing name still works, and new names work again once the children remove theirs
test_sbrk: “shm_get”, sbrk and “shm_get” never overlap, writes stay separate

For level 1, I tested sharing between processes:
test_share_two_procs: two separate processes find the same page by name and each sees the other's write
test_refcount: when one process removes a page, it survives for the other process. After the last “shm_rem”, the same name gives a zeroed page, which shows the old page was freed
test_rem_unmaps: a child that touches memory after “shm_rem” is killed by a page fault. The kernel prints one “usertrap()” line here, which is expected
test_syscall_io: data can be written to a pipe from one shared page and read into another, so system calls work on shared memory

For level 2, I tested shared memory across fork:
test_fork_inherit: a child sees the parent's regions at the same addresses without calling “shm_get”, and the parent sees the child's writes
test_fork_grandchild: regions pass down to a grandchild, and its writes are seen by both the child and the parent
test_fork_child_rem: a child's “shm_rem” does not affect the parent's mapping

For level 3, I tested that reference counts stay correct through fork, exit and exec:
test_exit_frees: a process that exits without calling “shm_rem” has its page freed
test_fork_exit_count: three children inherit a region and exit, the parent keeps its data, and the page is freed once the parent removes it
test_creator_exits_first: a region survives after the process that created it exits, as long as a grandchild still uses it
test_exit_no_leak: 15 rounds of children each map 8 new regions and exit without removing them (120 regions for a 32 entry table), and every round succeeds, so no table entries leak
test_exec: after “exec”, the new program no longer has the old mapping but can get the region again by name. The parent's data is not changed, and the page is freed after the parent removes it, which shows exec dropped the child's reference
Work Attributions
Level 0: Shambhavi Jayakumar
Level 1: Shambhavi Jayakumar
Level 2: Shambhavi Jayakumar
Level 3: Shambhavi Jayakumar





Scheduling
Levels Achieved - Level 5, Implemented and tested the scheduling system. I added process priorities, checked for priority changes, implemented a priority based scheduling queue, and implemented the HFS scheduling policy. The scheduler is now able to support Fixed Priority (FP) and HFS processes with runnable FP processes scheduled before HFS processes. 

Evaluation and Testing
Level 0, I implemented the prio_set() system call to allow a process to change the priority of other processes. Once I created this I ran a test program to make sure that a process’s priority could change successfully. I tested this by changing the priority of the current process to 4 and checking whether the system call was successful. 

Level 1, I added error checking to prio_set(). I tested invalid PIDs, negative priorities, and priorities that were above the maximum. I also tested attempting to change another process’s priority without permission as well as changing the priority of a child process. 

Level 2, I worked on the fixed-priority scheduling. This part was all about making sure that processes  could be placed in the correct queue based on their priority level. To do that I created a helper function in proc.c. I had an enqueue function that puts the processes into the current queue. A Dequeuing function where processes are removed when they are selected and a get next process function that basically should run based on its priority. I tested these functions by changing the priorities of multiple child processes, changing a pids more than once, and also changing the priority of a child process that is in a sleeping state. 

Level 3, I implemented the HFS queue which processes start at the highest priority and move to the lowest priority when they use the CPU. I also added the functionality of when HFS processes are in sleeping behavior they are then moved to the highest priority when they wake up. Just like the FP queue I also added a helper function for the HFS enqueue and HFS dequeue and get the next process as well. I tested the HFS priority changes, multiple HFS processes, and also whether a FP process runs before a HFS process. 

Level 4, I created tests to check that the fixed-priority queue works. In order to do some extensive testing, I used my knowledge on pipes so that I would be able to allow the child processes to send information back to the parent processes. Using pipes helped me keep track of when the child process started to run and then it also allowed me to keep track of the order in which the processes were scheduled. Using the information from the parent processes I was able to compare them with results for the expected fp scheduling order. Pipes really helped to debug and figure out issues I had in my level 2 code. I also used the uptime() system call to keep track of the count of timer ticks and this helped me see when the process started running and how long they ran for. Using uptime() and pipes it allowed me to compare the tick values that went through the pipes and check whether the scheduler was going correctly with the priority order and whether processes with the same priorities were following the round robin pattern. In my tests, I checked that the FP runs before HFS, processes with higher priorities would go first, and if a higher-priority process would interrupt and lower priority process. I also checked for the round-robin pattern when having two same priorities and I also tested invalid priorities and process IDs. 

Level 5, I created tests to check the HFS queue works properly. I tested whether a sleeping HFS process returns to the highest priority level once it wakes up. I also tested whether HFS processes would continue to get demoted until they reach the max priority level, which I set to be 4. By doing that I was able to check that processes could not get demoted past the max. The next thing I also tested was multiple processes running at the same time as well as a HFS process being changed into a FP process using prio_set(). 

Work Attribution:
Level 0: Jenita Gollamudi 
Level 1: Jenita Gollamudi 
Level 2: Jenita Gollamudi 
Level 3: Jenita Gollamudi 
Level 4: Jenita Gollamudi 
Level 5: Jenita Gollamudi  

