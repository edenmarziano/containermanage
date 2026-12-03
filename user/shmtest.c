//tests for shared memory (shm_get / shm_rem) level 0 and level 1

#include "kernel/types.h"
#include "kernel/stat.h"
#include "kernel/param.h"
#include "user/user.h"

#define PGSIZE 4096

static int failures;

static void check(char *what, int ok){
	if (ok) {
		printf("  pass: %s\n", what);
	} else {
		printf("  FAIL: %s\n", what);
		failures++;
	}
}

//build a name like "<prefix><n>" into buf
static char * mkname(char *buf, char *prefix, int n){
	int  len = strlen(prefix);
	char digits[12];
	int  d = 0;

	strcpy(buf, prefix);
	if (n == 0) digits[d++] = '0';
	while (n > 0) {
		digits[d++] = '0' + n % 10;
		n /= 10;
	}
	while (d > 0) buf[len++] = digits[--d];
	buf[len] = 0;
	return buf;
}

//wait for one child and return its exit status
static int waitstatus(void){
	int st = -100;
	wait(&st);
	return st;
}

//Level 0: system calls and kernel tracking
static void t_basic(void){
	printf("shm_get maps a zeroed, writable page; shm_rem removes it\n");
	char *p = shm_get("basic");
	check("shm_get returns an address", p != 0);
	if (p == 0) return;

	int zero = 1;
	for (int i = 0; i < PGSIZE; i++)
		if (p[i] != 0) zero = 0;
	check("new page is all zeros", zero);

	for (int i = 0; i < PGSIZE; i++) p[i] = i % 251;
	int same = 1;
	for (int i = 0; i < PGSIZE; i++)
		if (p[i] != (char)(i % 251)) same = 0;
	check("all 4096 bytes can be written and read back", same);

	check("shm_rem returns 0", shm_rem("basic") == 0);
	check("second shm_rem returns -1", shm_rem("basic") == -1);
}

static void t_bad_args(void){
	printf("bad names and pointers\n");
	char longname[SHM_NAMELEN + 1];
	char maxname[SHM_NAMELEN];

	for (int i = 0; i < SHM_NAMELEN; i++) longname[i] = 'x';
	longname[SHM_NAMELEN] = 0; // one character too long
	for (int i = 0; i < SHM_NAMELEN - 1; i++) maxname[i] = 'y';
	maxname[SHM_NAMELEN - 1] = 0; // longest allowed name

	check("shm_get(NULL) returns NULL", shm_get(0) == 0);
	check("shm_get(\"\") returns NULL", shm_get("") == 0);
	check("too-long name returns NULL", shm_get(longname) == 0);
	check("unmapped pointer returns NULL", shm_get((char *)0x7ffff000) == 0);
	check("longest allowed name works", shm_get(maxname) != 0);
	check("and can be removed", shm_rem(maxname) == 0);

	check("shm_rem(NULL) returns -1", shm_rem(0) == -1);
	check("shm_rem(\"\") returns -1", shm_rem("") == -1);
	check("shm_rem of unmapped pointer returns -1", shm_rem((char *)0x7ffff000) == -1);
	check("shm_rem of a name never mapped returns -1", shm_rem("nothere") == -1);
}

static void t_names(void){
	printf("a name is tracked once per process\n");
	char *a = shm_get("same");
	char *b = shm_get("same");
	check("same name twice gives the same address", a != 0 && a == b);
	check("one shm_rem removes it", shm_rem("same") == 0);

	a = shm_get("d1");
	b = shm_get("d2");
	check("different names give different addresses", a != 0 && b != 0 && a != b);
	if (a && b) {
		a[0] = 1;
		b[0] = 2;
		check("different names are different pages", a[0] == 1 && b[0] == 2);
	}
	shm_rem("d1");
	shm_rem("d2");
}

static void t_proc_limit(void){
	printf("per-process limit (NOSHM = %d)\n", NOSHM);
	char  name[16];
	char *addrs[NOSHM];
	int   ok = 1;

	for (int i = 0; i < NOSHM; i++) {
		addrs[i] = shm_get(mkname(name, "lim", i));
		if (addrs[i] == 0) ok = 0;
	}
	check("can map NOSHM regions", ok);
	int diff = 1;
	for (int i = 0; i < NOSHM; i++)
		for (int j = i + 1; j < NOSHM; j++)
			if (addrs[i] == addrs[j]) diff = 0;
	check("all NOSHM addresses are different", diff);
	check("one more region returns NULL", shm_get("onemore") == 0);
	check("a name already mapped still works", shm_get("lim0") == addrs[0]);

	int remok = 1;
	for (int i = 0; i < NOSHM; i++)
		if (shm_rem(mkname(name, "lim", i)) != 0) remok = 0;
	check("all of them can be removed", remok);
	check("can map again after removing", shm_get("onemore") != 0);
	shm_rem("onemore");
}

static void t_global_limit(void){
	printf("system-wide limit (SHM_MAXNUM = %d)\n", SHM_MAXNUM);
	int  nchild = (SHM_MAXNUM + NOSHM - 1) / NOSHM;
	int  ready[2], go[2];
	char name[16], c;

	pipe(ready);
	pipe(go);
	for (int k = 0; k < nchild; k++) {
		if (fork() == 0) {
			int ok    = 1;
			int first = k * NOSHM;
			int last  = first + NOSHM;
			if (last > SHM_MAXNUM) last = SHM_MAXNUM;
			for (int i = first; i < last; i++)
				if (shm_get(mkname(name, "g", i)) == 0) ok = 0;
			write(ready[1], ok ? "y" : "n", 1);
			read(go[0], &c, 1); // hold the regions until the parent is done
			for (int i = first; i < last; i++) shm_rem(mkname(name, "g", i));
			exit(0);
		}
	}
	int allok = 1;
	for (int k = 0; k < nchild; k++) {
		read(ready[0], &c, 1);
		if (c != 'y') allok = 0;
	}
	check("children together map SHM_MAXNUM regions", allok);
	check("a new name returns NULL when the table is full", shm_get("overflow") == 0);
	check("an existing name still works when the table is full", shm_get("g0") != 0);
	shm_rem("g0");

	for (int k = 0; k < nchild; k++) write(go[1], "x", 1);
	for (int k = 0; k < nchild; k++) waitstatus();
	check("a new name works once the regions are removed", shm_get("overflow") != 0);
	shm_rem("overflow");
	close(ready[0]);
	close(ready[1]);
	close(go[0]);
	close(go[1]);
}

static void t_sbrk(void){
	printf("shm_get and sbrk do not overlap\n");
	char *s1 = shm_get("sb1");
	char *h  = sbrk(PGSIZE);
	char *s2 = shm_get("sb2");

	check("shm_get, sbrk, shm_get all succeed", s1 != 0 && h != (char *)-1 && s2 != 0);
	if (s1 == 0 || h == (char *)-1 || s2 == 0) return;
	check("heap page does not overlap shared pages",
	      (h + PGSIZE <= s1 || h >= s1 + PGSIZE) && (h + PGSIZE <= s2 || h >= s2 + PGSIZE));
	s1[0] = 1;
	h[0]  = 2;
	s2[0] = 3;
	check("writes to each stay separate", s1[0] == 1 && h[0] == 2 && s2[0] == 3);
	sbrk(-PGSIZE);
	check("shrinking the heap leaves shared pages intact", s1[0] == 1 && s2[0] == 3);
	shm_rem("sb1");
	shm_rem("sb2");
}

//level 1: sharing between two processes

//Two children, A and B, are forked while the parent holds nothing, so neither inherits anything. They find the page purely by name.
//A creates "pair", writes 42, and signals B through a pipe.
//B maps "pair", checks for 42, writes 43, and signals back.
//A checks for 43.
//This proves sharing works in both directions. Both exit with 0 if their checks passed.
static void t_share_two_procs(void){
	printf("two separate processes share a page by name\n");
	int  a2b[2], b2a[2];
	char c;

	pipe(a2b);
	pipe(b2a);
	if (fork() == 0) { // process A
		int *p = (int *)shm_get("pair");
		if (p == 0) exit(1);
		p[0] = 42;
		write(a2b[1], "x", 1); // tell B we wrote
		read(b2a[0], &c, 1);   // wait for B's answer
		int ok = (p[0] == 43);
		shm_rem("pair");
		exit(ok ? 0 : 1);
	}
	if (fork() == 0) {           // process B
		read(a2b[0], &c, 1); // wait for A
		int *p = (int *)shm_get("pair");
		if (p == 0) exit(1);
		int ok = (p[0] == 42);
		p[0]   = 43;
		shm_rem("pair");
		write(b2a[1], "x", 1);
		exit(ok ? 0 : 1);
	}
	int s1 = waitstatus();
	int s2 = waitstatus();
	check("each process sees the other's write", s1 == 0 && s2 == 0);
	close(a2b[0]);
	close(a2b[1]);
	close(b2a[0]);
	close(b2a[1]);
}
//The child is forked before the parent maps anything, so it needs no fork support.
//The parent creates "rc", writes 5 (count = 1) and signals. The child maps it (count = 2) and sees 5.
//The child removes it (count = 1); the page must survive. The child maps it again and still sees 5.
//After the child exits, the parent still sees 5. The parent removes it (count = 0, page freed).
//A new shm_get("rc") returns a zeroed page, which proves the old one was really freed and a fresh one created.
static void t_refcount(void){
	printf("page is freed only when the last process removes it\n");
	int  go[2];
	char c;

	pipe(go);
	if (fork() == 0) { // forked before the parent maps anything
		read(go[0], &c, 1);
		char *q  = shm_get("rc");
		int   ok = (q != 0 && q[0] == 5);
		shm_rem("rc");
		q  = shm_get("rc"); // parent still has it: same data
		ok = ok && q != 0 && q[0] == 5;
		shm_rem("rc");
		exit(ok ? 0 : 1);
	}
	char *p = shm_get("rc");
	if (p) p[0] = 5;
	write(go[1], "x", 1);
	check("other process's rem does not free the page", waitstatus() == 0);
	check("this process still sees its data", p != 0 && p[0] == 5);
	shm_rem("rc");
	p = shm_get("rc");
	check("after the last rem, the name gives a fresh zeroed page", p != 0 && p[0] == 0);
	shm_rem("rc");
	close(go[0]);
	close(go[1]);
}

static void t_rem_unmaps(void){
	printf("shm_rem really unmaps the page\n");
	if (fork() == 0) {
		volatile char *p = shm_get("gone");
		if (p == 0) exit(1);
		p[0] = 1;
		if (shm_rem("gone") != 0) exit(1);
		printf("  (a usertrap message is expected next)\n");
		p[0] = 2; // must fault and kill this process
		exit(0);
	}
	check("touching removed memory kills the process", waitstatus() == -1);
}

static void t_syscall_io(void){
	printf("system calls can read and write shared pages\n");
	char *src = shm_get("io1");
	char *dst = shm_get("io2");
	int   fd[2];

	if (src == 0 || dst == 0) {
		check("shm_get", 0);
		return;
	}
	strcpy(src, "hello");
	pipe(fd);
	write(fd[1], src, 6); // kernel copies out of a shared page
	read(fd[0], dst, 6);  // kernel copies into a shared page
	check("pipe write/read through shared pages", strcmp(dst, "hello") == 0);
	close(fd[0]);
	close(fd[1]);
	shm_rem("io1");
	shm_rem("io2");
}

int
main(int argc, char *argv[])
{
	int level = -1; // -1 = all levels

	if (argc > 1) level = atoi(argv[1]);

	if (level == -1 || level == 0) {
		printf("=== shared memory level 0: system calls and tracking ===\n");
		t_basic();
		t_bad_args();
		t_names();
		t_proc_limit();
		t_global_limit();
		t_sbrk();
	}
	if (level == -1 || level == 1) {
		printf("=== shared memory level 1: sharing between processes ===\n");
		t_share_two_procs();
		t_refcount();
		t_rem_unmaps();
		t_syscall_io();
	}

	if (failures == 0) {
		printf("ALL SHM TESTS PASSED\n");
		exit(0);
	}
	printf("%d SHM TEST(S) FAILED\n", failures);
	exit(1);
	return 1; // not reached
}

//level 2 shared memory across fork
//The parent maps two regions and writes 11 and 12, then forks.
//Without calling shm_get, the child reads 11 and 12, so the mappings came with fork.
//shm_get("fk1") in the child returns the same address, so fork recorded the slot and no duplicate was made.
//The child writes 21 and 22, and the parent sees them, which proves they share the same physical pages, not copies.
static void t_fork_inherit(void){
	printf("fork: child shares the parent's regions\n");
	int *a = (int *)shm_get("fk1");
	int *b = (int *)shm_get("fk2");
	if (a == 0 || b == 0) {
		check("shm_get", 0);
		return;
	}
	a[0] = 11;
	b[0] = 12;
	if (fork() == 0) {
		int ok = (a[0] == 11 && b[0] == 12);// mappings came with fork
		ok = ok && (int *)shm_get("fk1") == a; //same address as parent
		a[0] = 21;
		b[0] = 22;
		if(ok){
			exit(0);
		}
		else{
			exit(1);
		}
	}
	check("child sees parent's data at the same addresses", waitstatus() == 0);
	check("parent sees the child's writes", a[0] == 21 && b[0] == 22);
	shm_rem("fk1");
	shm_rem("fk2");
}

static void t_fork_grandchild(void){
	printf("fork:regions pass down to grandchildren\n");
	int *p = (int *)shm_get("fkg");
	if (p == 0) {
		check("shm_get", 0);
		return;
	}
	p[0] = 1;
	if (fork() == 0) {
		if (fork() == 0) {
			p[0] = 3;// grandchild writes
			exit(0);
		}
		waitstatus();
		if(p[0]==3){//child sees grandchild's write
			exit(0);
		}
		else{
			exit(1);
		}
	}
	check("child sees the grandchild's write", waitstatus() == 0);
	check("parent sees the grandchild's write", p[0] == 3);
	shm_rem("fkg");
}

static void t_fork_child_rem(void){
	printf("fork: child's shm_rem does not affect the parent\n");
	char *p = shm_get("fkr");
	if (p) p[0] = 5;
	if (fork() == 0) {
		if (shm_rem("fkr") != 0){
			exit(1);
		} 
		char *q = shm_get("fkr");
		if(q != 0 && q[0] == 5){
			exit(0);
		}
		else{
			exit(1);
		}
	}
	check("child can remove it and get it again", waitstatus() == 0);
	check("parent's mapping still works", p != 0 && p[0] == 5);
	shm_rem("fkr");
}

//             LEVEL 3 TESTING
//A child creates "ex", writes 9, and exits without calling shm_rem.
//Exit's cleanup brings the count to 0 and frees the page, so the parent's shm_get("ex") returns a zeroed page.
static void t_exit_frees(void){
	printf("exit: a region used by one process is freed\n");
	if (fork() == 0) {
		char *p = shm_get("ex");
		if (p) p[0] = 9;
		exit(0); // no shm_rem on purpose
	}
	waitstatus();
	char *p = shm_get("ex");
	check("page freed when its only user exited", p != 0 && p[0] == 0);
	shm_rem("ex");
}
//The parent maps "fe" = 5. Three times, it forks a child that exits immediately (count 1 → 2 → 1).
//The parent's data is still 5. The parent removes it, and a new shm_get returns zeros, so it was freed exactly when it should be.
//If the counting were off by one, the page would either disappear early (data lost) or never be freed (the parent would still see 5).
static void
t_fork_exit_count(void){
	printf("fork + exit: the count goes up and back down\n");
	char *p = shm_get("fe");
	if (p) p[0] = 5;
	for (int i = 0; i < 3; i++) {
		if (fork() == 0) exit(0); // each child inherits it, then exits
		waitstatus();
	}
	check("parent's data survives its children exiting", p != 0 && p[0] == 5);
	shm_rem("fe");
	p = shm_get("fe");
	check("after the parent's rem the page is freed", p != 0 && p[0] == 0);
	shm_rem("fe");
}

//A child creates "orph" = 5 and forks a grandchild (count = 2), then exits right away (count = 1).
//The grandchild sleeps briefly to make sure its parent has exited, reads 5, removes it (count = 0), and sends 'y' through a pipe.
//A pipe is needed because the test's main process can't wait() for a grandchild; xv6 hands orphans to init.
static void
t_creator_exits_first(void){
	printf("exit: a region survives while any process still maps it\n");
	int  fd[2];
	char c = 'n';

	pipe(fd);
	if (fork() == 0) {
		char *p = shm_get("orph");
		if (p == 0) exit(1);
		p[0] = 5;
		if (fork() == 0) { // grandchild inherits the region
			sleep(5);  // let its parent exit first
			char r;
			if (p[0] == 5){
				r = 'y';
			}
			else{
				r = 'n';
			}
			shm_rem("orph");
			write(fd[1], &r, 1);
			exit(0);
		}
		exit(0);
	}
	waitstatus();
	read(fd[0], &c, 1);
	check("grandchild still sees the data after the creator exited", c == 'y');
	close(fd[0]);
	close(fd[1]);
}

//15 rounds; each child maps 8 new names (120 names in total) and exits without removing them.
//The table holds only 32. If exit didn't release entries, it would fill up by round 5 and shm_get would start failing.
//Every round passing proves entries are freed on exit.
static void
t_exit_no_leak(void)
{
	printf("exit: the global table does not leak\n");
	char name[16];
	int  rounds = (SHM_MAXNUM / NOSHM + 1) * 3; // fills the table 3+ times over

	for (int r = 0; r < rounds; r++) {
		if (fork() == 0) {
			for (int i = 0; i < NOSHM; i++) {
				char *p = shm_get(mkname(name, "lk", r * NOSHM + i));
				if (p == 0) exit(1);
				p[0] = 1;
			}
			exit(0); // never calls shm_rem
		}
		if (waitstatus() != 0) {
			check("a child could map NOSHM new regions every round", 0);
			return;
		}
	}
	check("a child could map NOSHM new regions every round", 1);
}
//The parent maps "exc" = 77, and a child inherits it (count = 2).
//The child runs exec("/shmtest", ["shmtest", "execchild"]), so shmtest re-runs itself in a special mode. main checks for the execchild argument first.
//exec's cleanup drops the child's mapping (count = 1). In the new program:
//shm_rem("exc") returns -1, so it's not mapped anymore;
//shm_get("exc") finds the existing region and still sees 77, because the parent still has it.
//The new program then removes it and exits 0.
//The parent removes its own mapping, and a new shm_get returns zeros. That proves exec really subtracted the child's reference; otherwise the page would never have been freed.
static void
t_exec(void)
{
	printf("exec: the new program starts without the old regions\n");
	int *p = (int *)shm_get("exc");
	if (p == 0) {
		check("shm_get", 0);
		return;
	}
	p[0] = 77;
	if (fork() == 0) { // child inherits "exc", then execs
		char *argv[] = {"shmtest", "execchild", 0};
		exec("/shmtest", argv);
		exit(2); // exec failed
	}
	check("after exec: old mapping gone, can get it again by name", waitstatus() == 0);
	check("parent's data unchanged", p[0] == 77);
	shm_rem("exc");
	p = (int *)shm_get("exc");
	check("exec dropped the child's reference (page freed)", p != 0 && p[0] == 0);
	shm_rem("exc");
}

// Runs inside the exec'd child of t_exec.
static void
execchild(void)
{
	if (shm_rem("exc") != -1) exit(1); //must not be mapped after exec
	int *q = (int *)shm_get("exc");
	if (q == 0 || q[0] != 77) exit(1); //the parent still has it
	shm_rem("exc");
	exit(0);
}

int
main(int argc, char *argv[])
{
	int level = -1; // -1 = all levels

	if (argc > 1 && strcmp(argv[1], "execchild") == 0) execchild();
	if (argc > 1) level = atoi(argv[1]);

	if (level == -1 || level == 0) {
		printf("shared memory level 0: system calls and tracking\n");
		t_basic();
		t_bad_args();
		t_names();
		t_proc_limit();
		t_global_limit();
		t_sbrk();
	}
	// if (level == -1 || level == 1) {
	// 	printf("shared memory level 1: sharing between processes\n");
	// 	t_share_two_procs();
	// 	t_refcount();
	// 	t_rem_unmaps();
	// 	t_syscall_io();
	// }
	// if (level == -1 || level == 2) {
	// 	printf("shared memory level 2: fork\n");
	// 	t_fork_inherit();
	// }
	// if (level == -1 || level == 3) {
	// 	printf("=== shared memory level 3: fork/exit/exec reference counts ===\n");
	// 	t_exit_frees();
	// 	t_fork_exit_count();
	// }

	if (failures == 0) {
		printf("ALL SHM TESTS PASSED\n");
		exit(0);
	}
	printf("%d SHM TEST(S) FAILED\n", failures);
	exit(1);
	return 1; // not reached
}