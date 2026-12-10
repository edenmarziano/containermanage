#include "kernel/types.h"
#include "kernel/stat.h"
#include "kernel/param.h"
#include "user/user.h"

#define PAGE_SIZE 4096

//pipe() gives two fds: [0] is the read end and [1] is the write end
#define READ_END 0
#define WRITE_END 1

// sbrk() returns this when it fails
#define SBRK_FAILED ((char *)-1)

//an address nothing is mapped at in this program
#define UNMAPPED_ADDRESS ((char *)0x7ffff000)

//level value that means run every level
#define ALL_LEVELS -1

static int failed_checks = 0;

//print pass or FAIL for one check and count the fails
static void check(char *description, int passed)
{
	if (passed) {
		printf("  pass: %s\n", description);
	} else {
		printf("  FAIL: %s\n", description);
		failed_checks = failed_checks + 1;
	}
}

// builds a name like "lim3" (prefix + number) since xv6 has no sprintf
static char *make_name(char *name_buffer, char *prefix, int number)
{
	char digits_backwards[12];
	int  digit_count = 0;

	//grab the digits from last to first, 0 still needs one digit
	if (number == 0) {
		digits_backwards[0] = '0';
		digit_count = 1;
	}
	while (number > 0) {
		digits_backwards[digit_count] = '0' + (number % 10);
		digit_count = digit_count + 1;
		number = number / 10;
	}

	//copy the prefix, then the digits in the right order
	strcpy(name_buffer, prefix);
	int length = strlen(prefix);
	for (int digit = digit_count - 1; digit >= 0; digit--) {
		name_buffer[length] = digits_backwards[digit];
		length= length + 1;
	}
	name_buffer[length] = '\0';
	return name_buffer;
}

// wait for one child to finish and return its exit status
static int wait_for_child(void)
{
	int exit_status = -100; // stays -100 if there was no child to wait for
	wait(&exit_status);
	return exit_status;
}

// returns 1 if the two 4096-byte pages overlap
static int pages_overlap(char *first_page, char *second_page)
{
	if (first_page + PAGE_SIZE <= second_page) {
		return 0; // first page ends before the second one starts
	}
	if (second_page + PAGE_SIZE <= first_page) {
		return 0; // second page ends before the first one starts
	}
	return 1;
}

// level 0: system calls and tracking

// shm_get gives a zeroed page that can fully write to, shm_rem removes it once
static void test_basic(void)
{
	printf("shm_get maps a zeroed, writable page; shm_rem removes it\n");
	char *page = shm_get("basic");
	check("shm_get returns an address", page != 0);
	if (page == 0) {
		return;
	}

	int all_zero = 1;
	for (int byte = 0; byte < PAGE_SIZE; byte++) {
		if (page[byte] != 0) {
			all_zero = 0;
		}
	}
	check("new page is all zeros", all_zero);

	// write a different value into every byte, then read them all back
	for (int byte = 0; byte < PAGE_SIZE; byte++) {
		page[byte] = byte % 251;
	}
	int all_match = 1;
	for (int byte = 0; byte < PAGE_SIZE; byte++) {
		char expected = byte % 251;
		if (page[byte] != expected) {
			all_match = 0;
		}
	}
	check("all 4096 bytes can be written and read back", all_match);

	check("shm_rem returns 0", shm_rem("basic") == 0);
	check("second shm_rem returns -1", shm_rem("basic") == -1);
}

// bad names should all fail, the longest allowed name should work
static void test_bad_args(void)
{
	printf("bad names and pointers\n");
	char too_long_name[SHM_NAMELEN + 1];
	char longest_name[SHM_NAMELEN];

	// SHM_NAMELEN letters is one too many since the name and its '\0' have to fit
	for (int letter = 0; letter < SHM_NAMELEN; letter++) {
		too_long_name[letter] = 'x';
	}
	too_long_name[SHM_NAMELEN] = '\0';

	// SHM_NAMELEN - 1 letters is the longest name allowed
	for (int letter = 0; letter < SHM_NAMELEN - 1; letter++) {
		longest_name[letter] = 'y';
	}
	longest_name[SHM_NAMELEN - 1] = '\0';

	check("shm_get(NULL) returns NULL", shm_get(0) == 0);
	check("shm_get(\"\") returns NULL", shm_get("") == 0);
	check("too-long name returns NULL", shm_get(too_long_name) == 0);
	check("unmapped pointer returns NULL", shm_get(UNMAPPED_ADDRESS) == 0);
	check("longest allowed name works", shm_get(longest_name) != 0);
	check("and can be removed", shm_rem(longest_name) == 0);

	check("shm_rem(NULL) returns -1", shm_rem(0) == -1);
	check("shm_rem(\"\") returns -1", shm_rem("") == -1);
	check("shm_rem of unmapped pointer returns -1", shm_rem(UNMAPPED_ADDRESS) == -1);
	check("shm_rem of a name never mapped returns -1", shm_rem("nothere") == -1);
}

// same name twice gives one mapping, different names give different pages
static void test_names(void)
{
	printf("a name is tracked once per process\n");
	char *first_try  = shm_get("same");
	char *second_try = shm_get("same");
	check("same name twice gives the same address", first_try != 0 && first_try == second_try);
	check("one shm_rem removes it", shm_rem("same") == 0);

	char *page_one = shm_get("d1");
	char *page_two = shm_get("d2");
	check("different names give different addresses", page_one != 0 && page_two != 0 && page_one != page_two);
	if (page_one != 0 && page_two != 0) {
		page_one[0] = 1;
		page_two[0] = 2;
		check("different names are different pages", page_one[0] == 1 && page_two[0] == 2);
	}
	shm_rem("d1");
	shm_rem("d2");
}

// one process can map NOSHM regions and no more
static void test_proc_limit(void)
{
	printf("per-process limit (NOSHM = %d)\n", NOSHM);
	char  name[SHM_NAMELEN];
	char *addresses[NOSHM];

	int all_mapped = 1;
	for (int region = 0; region < NOSHM; region++) {
		addresses[region] = shm_get(make_name(name, "lim", region));
		if (addresses[region] == 0) {
			all_mapped = 0;
		}
	}
	check("can map NOSHM regions", all_mapped);

	int all_different = 1;
	for (int first = 0; first < NOSHM; first++) {
		for (int second = first + 1; second < NOSHM; second++) {
			if (addresses[first] == addresses[second]) {
				all_different = 0;
			}
		}
	}
	check("all NOSHM addresses are different", all_different);
	check("one more region returns NULL", shm_get("onemore") == 0);
	check("a name already mapped still works", shm_get("lim0") == addresses[0]);

	int all_removed = 1;
	for (int region = 0; region < NOSHM; region++) {
		if (shm_rem(make_name(name, "lim", region)) != 0) {
			all_removed = 0;
		}
	}
	check("all of them can be removed", all_removed);
	check("can map again after removing", shm_get("onemore") != 0);
	shm_rem("onemore");
}

//the whole system can have SHM_MAXNUM regions and no more
//a few children each map NOSHM regions until the table is full
static void test_global_limit(void)
{
	printf("system-wide limit (SHM_MAXNUM = %d)\n", SHM_MAXNUM);
	char name[SHM_NAMELEN];
	char message;
	int  children_ready[2]; // children tell the parent they mapped their regions
	int  parent_done[2];//parent tells the children they can finish

	int number_of_children = SHM_MAXNUM / NOSHM;
	if (SHM_MAXNUM % NOSHM != 0) {
		number_of_children = number_of_children + 1;
	}

	pipe(children_ready);
	pipe(parent_done);
	for (int child = 0; child < number_of_children; child++) {
		if (fork() == 0) {
			// this child maps region numbers first to last-1
			int first = child * NOSHM;
			int last  = first + NOSHM;
			if (last > SHM_MAXNUM) {
				last = SHM_MAXNUM;
			}

			int all_mapped = 1;
			for (int region = first; region < last; region++) {
				if (shm_get(make_name(name, "g", region)) == 0) {
					all_mapped = 0;
				}
			}
			if (all_mapped) {
				write(children_ready[WRITE_END], "y", 1);
			} else {
				write(children_ready[WRITE_END], "n", 1);
			}

			read(parent_done[READ_END], &message, 1); // hold the regions until the parent is done
			for (int region = first; region < last; region++) {
				shm_rem(make_name(name, "g", region));
			}
			exit(0);
		}
	}

	int every_child_ok = 1;
	for (int child = 0; child < number_of_children; child++) {
		read(children_ready[READ_END], &message, 1);
		if (message != 'y') {
			every_child_ok = 0;
		}
	}
	check("children together map SHM_MAXNUM regions", every_child_ok);
	check("a new name returns NULL when the table is full", shm_get("overflow") == 0);
	check("an existing name still works when the table is full", shm_get("g0") != 0);
	shm_rem("g0");

	for (int child = 0; child < number_of_children; child++) {
		write(parent_done[WRITE_END], "x", 1);
	}
	for (int child = 0; child < number_of_children; child++) {
		wait_for_child();
	}
	check("a new name works once the regions are removed", shm_get("overflow") != 0);
	shm_rem("overflow");

	close(children_ready[READ_END]);
	close(children_ready[WRITE_END]);
	close(parent_done[READ_END]);
	close(parent_done[WRITE_END]);
}

// shared pages and the heap from sbrk should never overlap
static void test_sbrk(void)
{
	printf("shm_get and sbrk do not overlap\n");
	char *shared_one  = shm_get("sb1");
	char *heap_page   = sbrk(PAGE_SIZE);
	char *shared_two  = shm_get("sb2");
	int   all_succeed = shared_one != 0 && heap_page != SBRK_FAILED && shared_two != 0;

	check("shm_get, sbrk, shm_get all succeed", all_succeed);
	if (!all_succeed) {
		return;
	}
	check("heap page does not overlap shared pages", !pages_overlap(heap_page, shared_one) && !pages_overlap(heap_page, shared_two));

	shared_one[0] = 1;
	heap_page[0]  = 2;
	shared_two[0] = 3;
	check("writes to each stay separate", shared_one[0] == 1 && heap_page[0] == 2 && shared_two[0] == 3);

	sbrk(-PAGE_SIZE);// give the heap page back
	check("shrinking the heap leaves shared pages intact", shared_one[0] == 1 && shared_two[0] == 3);
	shm_rem("sb1");
	shm_rem("sb2");
}

// level 1: sharing between processes

//two children A and B can only find the page by its name (the parent has none)
//A writes 42, B checks for 42 and writes 43, then A checks for 43
static void test_share_two_procs(void)
{
	printf("two separate processes share a page by name\n");
	char message;
	int  a_to_b[2];// A tells B it wrote 42
	int  b_to_a[2];// B tells A it wrote 43

	pipe(a_to_b);
	pipe(b_to_a);

	if (fork() == 0) {// process A
		char *page = shm_get("pair");
		if (page == 0) {
			exit(1);
		}
		page[0] = 42;
		write(a_to_b[WRITE_END], "x", 1);
		read(b_to_a[READ_END], &message, 1);// wait for B
		int saw_43 = (page[0] == 43);
		shm_rem("pair");
		if (saw_43) {
			exit(0);
		} else {
			exit(1);
		}
	}

	if (fork() == 0) { // process B
		read(a_to_b[READ_END], &message, 1); // wait for A
		char *page = shm_get("pair");
		if (page == 0) {
			exit(1);
		}
		int saw_42 = (page[0] == 42);
		page[0]    = 43;
		shm_rem("pair");
		write(b_to_a[WRITE_END], "x", 1);
		if (saw_42) {
			exit(0);
		} else {
			exit(1);
		}
	}

	int status_a = wait_for_child();
	int status_b = wait_for_child();
	check("each process sees the other's write", status_a == 0 && status_b == 0);
	close(a_to_b[READ_END]);
	close(a_to_b[WRITE_END]);
	close(b_to_a[READ_END]);
	close(b_to_a[WRITE_END]);
}

// the child is forked before the parent maps anything
//parent maps "rc" (count 1), child maps it (count 2), removes it (count 1)
//and maps it again, the page has to survive until the parent removes it too
//after that (count 0) the same name gives a fresh zeroed page
static void test_refcount(void)
{
	printf("page is freed only when the last process removes it\n");
	char message;
	int  parent_ready[2]; //parent tells the child it wrote 5

	pipe(parent_ready);
	if (fork() == 0) {
		read(parent_ready[READ_END], &message, 1);
		int   all_ok = 1;
		char *page   = shm_get("rc");
		if (page == 0 || page[0] != 5) {
			all_ok = 0;
		}
		shm_rem("rc");

		page = shm_get("rc");// parent still has it so the data is still there
		if (page == 0 || page[0] != 5) {
			all_ok = 0;
		}
		shm_rem("rc");

		if (all_ok) {
			exit(0);
		} else {
			exit(1);
		}
	}

	char *page = shm_get("rc");
	if (page != 0) {
		page[0] = 5;
	}
	write(parent_ready[WRITE_END], "x", 1);
	check("other process's rem does not free the page", wait_for_child() == 0);
	check("this process still sees its data", page != 0 && page[0] == 5);

	shm_rem("rc");
	page = shm_get("rc");
	check("after the last rem, the name gives a fresh zeroed page", page != 0 && page[0] == 0);
	shm_rem("rc");
	close(parent_ready[READ_END]);
	close(parent_ready[WRITE_END]);
}

// child writes to its page after removing it
// the page isn't mapped anymore so it faults and the kernel kills it (status -1)
static void test_rem_unmaps(void)
{
	printf("shm_rem really unmaps the page\n");
	if (fork() == 0) {
		//volatile makes the compiler actually do every write to this page
		volatile char *page = shm_get("gone");
		if (page == 0) {
			exit(1);
		}
		page[0] = 1;
		if (shm_rem("gone") != 0) {
			exit(1);
		}
		printf("  (a usertrap message is expected next)\n");
		page[0] = 2; // should fault and kill this process
		exit(0);// never gets here if shm_rem works
	}
	check("touching removed memory kills the process", wait_for_child() == -1);
}

// the kernel can copy data out of a shared page (write) and into one (read)
static void test_syscall_io(void)
{
	printf("system calls can read and write shared pages\n");
	char *source      = shm_get("io1");
	char *destination = shm_get("io2");
	int   message_pipe[2];

	if (source == 0 || destination == 0) {
		check("shm_get returns an address", 0);
		return;
	}
	strcpy(source, "hello");
	pipe(message_pipe);
	write(message_pipe[WRITE_END], source, 6); // 6 bytes: "hello" plus its '\0'
	read(message_pipe[READ_END], destination, 6);
	check("pipe write/read through shared pages", strcmp(destination, "hello") == 0);
	close(message_pipe[READ_END]);
	close(message_pipe[WRITE_END]);
	shm_rem("io1");
	shm_rem("io2");
}

// level 2: shared memory across fork

//parent maps two regions, writes 11 and 12, then forks
//the child should see both values without calling shm_get, get the same
//address back from shm_get, and write 21 and 22 for the parent to see
static void test_fork_inherit(void)
{
	printf("fork: child shares the parent's regions\n");
	char *first_page  = shm_get("fk1");
	char *second_page = shm_get("fk2");
	if (first_page == 0 || second_page == 0) {
		check("shm_get returns an address", 0);
		return;
	}
	first_page[0]  = 11;
	second_page[0] = 12;

	if (fork() == 0) {
		int all_ok = 1;
		if (first_page[0] != 11 || second_page[0] != 12) {
			all_ok = 0; // the mappings didn't come with fork
		}
		if (shm_get("fk1") != first_page) {
			all_ok = 0; //not the same address as the parent
		}
		first_page[0]  = 21;
		second_page[0] = 22;
		if (all_ok) {
			exit(0);
		} else {
			exit(1);
		}
	}
	check("child sees parent's data at the same addresses", wait_for_child() == 0);
	check("parent sees the child's writes", first_page[0] == 21 && second_page[0] == 22);
	shm_rem("fk1");
	shm_rem("fk2");
}

// regions pass down two generations, the grandchild's write shows up for
// its parent and for the original process
static void test_fork_grandchild(void)
{
	printf("fork: regions pass down to grandchildren\n");
	char *page = shm_get("fkg");
	if (page == 0) {
		check("shm_get returns an address", 0);
		return;
	}
	page[0] = 1;

	if (fork() == 0) {
		if (fork() == 0) {
			page[0] = 3; // grandchild writes
			exit(0);
		}
		wait_for_child();
		if (page[0] == 3) {
			exit(0); // child sees the grandchild's write
		} else {
			exit(1);
		}
	}
	check("child sees the grandchild's write", wait_for_child() == 0);
	check("parent sees the grandchild's write", page[0] == 3);
	shm_rem("fkg");
}

//child removes its copy; the parent's copy should keep working
static void test_fork_child_rem(void)
{
	printf("fork: child's shm_rem does not affect the parent\n");
	char *page = shm_get("fkr");
	if (page != 0) {
		page[0] = 5;
	}

	if (fork() == 0) {
		if (shm_rem("fkr") != 0) {
			exit(1);
		}
		char *page_again = shm_get("fkr");
		if (page_again != 0 && page_again[0] == 5) {
			exit(0);
		} else {
			exit(1);
		}
	}
	check("child can remove it and get it again", wait_for_child() == 0);
	check("parent's mapping still works", page != 0 && page[0] == 5);
	shm_rem("fkr");
}

// level 3: reference counts across fork, exit and exec

// child makes "ex" and exits without calling shm_rem
// exit drops the count to 0 and frees the page, so the parent gets a fresh zeroed one
static void test_exit_frees(void)
{
	printf("exit: a region used by one process is freed\n");
	if (fork() == 0) {
		char *page = shm_get("ex");
		if (page != 0) {
			page[0] = 9;
		}
		exit(0);// no shm_rem on purpose
	}
	wait_for_child();
	char *page = shm_get("ex");
	check("page freed when its only user exited", page != 0 && page[0] == 0);
	shm_rem("ex");
}

// parent maps "fe" and writes 5, then three children inherit it and exit
//(count goes 1 -> 2 -> 1 each time), the parent keeps its data and the page gets freed once the parent removes it
static void test_fork_exit_count(void)
{
	printf("fork + exit: the count goes up and back down\n");
	char *page = shm_get("fe");
	if (page != 0) {
		page[0] = 5;
	}
	for (int child = 0; child < 3; child++) {
		if (fork() == 0) {
			exit(0); //inherits the region then exits right away
		}
		wait_for_child();
	}
	check("parent's data survives its children exiting", page != 0 && page[0] == 5);

	shm_rem("fe");
	page = shm_get("fe");
	check("after the parent's rem the page is freed", page != 0 && page[0] == 0);
	shm_rem("fe");
}

// child makes "orph", forks a grandchild (count 2), then exits (count 1)
// the grandchild should still see the data, removes it (count 0), and reports back through a pipe since we can only wait() for our own children
static void test_creator_exits_first(void)
{
	printf("exit: a region survives while any process still maps it\n");
	char answer = 'n';
	int  result_pipe[2];

	pipe(result_pipe);
	if (fork() == 0) {
		char *page = shm_get("orph");
		if (page == 0) {
			exit(1);
		}
		page[0] = 5;

		if (fork() == 0) { //grandchild inherits the region
			sleep(5);// give its parent time to exit first
			char reply;
			if (page[0] == 5) {
				reply = 'y';
			} else {
				reply = 'n';
			}
			shm_rem("orph");
			write(result_pipe[WRITE_END], &reply, 1);
			exit(0);
		}
		exit(0);
	}
	wait_for_child();
	read(result_pipe[READ_END], &answer, 1);
	check("grandchild still sees the data after the creator exited", answer == 'y');
	close(result_pipe[READ_END]);
	close(result_pipe[WRITE_END]);
}

//lots of children each map NOSHM new regions and exit without removing them
//that's way more names than the table holds, so if exit didn't free table entries shm_get would start failing
static void test_exit_no_leak(void)
{
	printf("exit: the global table does not leak\n");
	char name[SHM_NAMELEN];
	int  rounds_to_fill_table = SHM_MAXNUM / NOSHM + 1;
	int  rounds               = rounds_to_fill_table * 3; // fill the table 3+ times over

	for (int round = 0; round < rounds; round++) {
		if (fork() == 0) {
			for (int region = 0; region < NOSHM; region++) {
				int   name_number = round * NOSHM + region; //every name is new
				char *page        = shm_get(make_name(name, "lk", name_number));
				if (page == 0) {
					exit(1);
				}
				page[0] = 1;
			}
			exit(0); // never calls shm_rem
		}
		if (wait_for_child() != 0) {
			check("a child could map NOSHM new regions every round", 0);
			return;
		}
	}
	check("a child could map NOSHM new regions every round", 1);
}

//parent maps "exc" and writes 77, a child inherits it (count 2) and runs exec("/shmtest", "execchild") so this program starts over and runs exec_child()
//exec drops the child's mapping (count 1), then once the parent removes its own mapping the page gets freed
static void test_exec(void)
{
	printf("exec: the new program starts without the old regions\n");
	char *page = shm_get("exc");
	if (page == 0) {
		check("shm_get returns an address", 0);
		return;
	}
	page[0] = 77;

	if (fork() == 0) {
		char *arguments[] = {"shmtest", "execchild", 0};
		exec("/shmtest", arguments);
		exit(2); //only gets here if exec failed
	}
	check("after exec: old mapping gone, can get it again by name", wait_for_child() == 0);
	check("parent's data unchanged", page[0] == 77);

	shm_rem("exc");
	page = shm_get("exc");
	check("exec dropped the child's reference (page freed)", page != 0 && page[0] == 0);
	shm_rem("exc");
}

//runs in test_exec's child after exec, the old mapping should be gone
//but the region still exists since the parent has it
static void exec_child(void)
{
	if (shm_rem("exc") != -1) {
		exit(1); //still mapped after exec, that's wrong
	}
	char *page = shm_get("exc");
	if (page == 0 || page[0] != 77) {
		exit(1); //the parent's data should still be there
	}
	shm_rem("exc");
	exit(0);
}

int main(int argc, char *argv[])
{
	int level = ALL_LEVELS;

	if (argc > 1 && strcmp(argv[1], "execchild") == 0) {
		exec_child(); //started by test_exec, never returns
	}
	if (argc > 1) {
		level = atoi(argv[1]);
	}

	if (level == ALL_LEVELS || level == 0) {
		printf("shared memory level 0: system calls and tracking\n");
		test_basic();
		test_bad_args();
		test_names();
		test_proc_limit();
		test_global_limit();
		test_sbrk();
	}
	if (level == ALL_LEVELS || level == 1) {
		printf("shared memory level 1: sharing between processes\n");
		test_share_two_procs();
		test_refcount();
		test_rem_unmaps();
		test_syscall_io();
	}
	if (level == ALL_LEVELS || level == 2) {
		printf("shared memory level 2: fork\n");
		test_fork_inherit();
		test_fork_grandchild();
		test_fork_child_rem();
	}
	if (level == ALL_LEVELS || level == 3) {
		printf("shared memory level 3: fork/exit/exec reference counts\n");
		test_exit_frees();
		test_fork_exit_count();
		test_creator_exits_first();
		test_exit_no_leak();
		test_exec();
	}

	if (failed_checks == 0) {
		printf("ALL SHM TESTS PASSED\n");
		exit(0);
	}
	printf("%d SHM TEST(S) FAILED\n", failed_checks);
	exit(1);
	return 1; //not reached since exit() doesn't return
}
