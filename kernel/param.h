#define NPROC 64                  // maximum number of processes
#define NCPU 8                    // maximum number of CPUs
#define NOFILE 16                 // open files per process
#define NFILE 100                 // open files per system
#define NINODE 50                 // maximum number of active i-nodes
#define NDEV 10                   // maximum major device number
#define ROOTDEV 1                 // device number of file system root disk
#define MAXARG 32                 // max exec arguments
#define MAXOPBLOCKS 10            // max # of blocks any FS op writes
#define LOGSIZE (MAXOPBLOCKS * 3) // max data blocks in on-disk log
#define NBUF (MAXOPBLOCKS * 3)    // size of disk block cache
#define FSSIZE 2000               // size of file system in blocks
#define MAXPATH 128               // maximum file path name
#define USERSTACK 1               // user stack pages


#define SHM_MAXNUM 32             // shared memory regions in the whole system
#define SHM_NAMELEN 16            // max shared memory name length (including the 0)
#define NOSHM 8                   // shared memory regions per process

#define MUX_MAXNUM 32             // global mutexes 
#define MUX_NAMELEN 16
#define NOMUX       8             // per process mutex id's 


#define SCHED_PRIO_MAX 15 //maximum priority level LVL 1
#define HFS_PRIO_MAX 4 //max prioirty levels for HFS queue (level 3) 

