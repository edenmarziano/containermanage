struct stat;

// system calls
int   fork(void);
int   exit(int);
int   wait(int *);
int   pipe(int *);
int   write(int, const void *, int);
int   read(int, void *, int);
int   close(int);
int   kill(int);
int   exec(const char *, char **);
int   open(const char *, int);
int   mknod(const char *, short, short);
int   unlink(const char *);
int   fstat(int fd, struct stat *);
int   link(const char *, const char *);
int   mkdir(const char *);
int   chdir(const char *);
int   dup(int);
int   getpid(void);
char *sbrk(int);
int   sleep(int);
int   uptime(void);

int   mutex_create(char*);
int   mutex_delete(int);
int mutex_lock(int);
int mutex_unlock(int); 
int cv_wait(int);
int cv_signal(int); 

int cm_create_and_enter(void);
int cm_setroot(char *path, int path_len);
int cm_maxproc(int nproc);

char *shm_get(char *);
int   shm_rem(char *);


int prio_set(int pid, int priority);


// ulib.c
int   stat(const char *, struct stat *);
char *strcpy(char *, const char *);
void *memmove(void *, const void *, int);
char *strchr(const char *, char c);
int   strcmp(const char *, const char *);
void  fprintf(int, const char *, ...) __attribute__((format(printf, 2, 3)));
void  printf(const char *, ...) __attribute__((format(printf, 1, 2)));
char *gets(char *, int max);
uint  strlen(const char *);
void *memset(void *, int, uint);
int   atoi(const char *);
int   memcmp(const void *, const void *, uint);
void *memcpy(void *, const void *, uint);

// umalloc.c
void *malloc(uint);
void  free(void *);
