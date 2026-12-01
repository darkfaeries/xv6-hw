#include "kernel/types.h"
#include "kernel/stat.h"
#include "kernel/param.h"
#include "user/user.h"

static void
check(int ok, const char* what)
{
	if (!ok) {
		fprintf(2, "FAIL: %s\n", what);
		exit(1);
	}
}

static void
wait_child(int pid)
{
	int status;
	check(wait(&status) == pid && status == 0, "child status");
}

static void
test_io(void)
{
	int fd = mutex();
	char c = 'x';
	struct stat st;
	check(fd >= 0, "mutex");
	check(read(fd, &c, 1) < 0, "read mutex");
	check(write(fd, &c, 1) < 0, "write mutex");
	check(fstat(fd, &st) < 0, "fstat mutex");
	check(close(fd) == 0, "close mutex");
	printf("OK: read, write, fstat rejected\n");
}

static void
test_nonowner(void)
{
	int a = mutex(), b = mutex();
	check(mutex_lock(a) == 0 && mutex_lock(b) == 0, "parent locks");
	int pid = fork();
	check(pid >= 0, "fork");
	if (pid == 0) {
		check(mutex_unlock(a) < 0, "foreign unlock");
		check(close(a) == 0, "foreign close");
		exit(0);  // close b from child
	}
	wait_child(pid);
	check(mutex_unlock(a) == 0, "parent owns a after close");
	check(mutex_unlock(b) == 0, "parent owns b after exit");
	check(close(a) == 0 && close(b) == 0, "close parent descriptors");
	printf("OK: foreign unlock rejected, foreign close and exit preserve ownership\n");
}

static void
test_owner(void)
{
	int a = mutex(), b = mutex();
	int ready[2], done[2];
	char token = 'x';
	check(a >= 0 && b >= 0, "mutex");
	check(pipe(ready) == 0 && pipe(done) == 0, "pipe");
	int pid = fork();
	check(pid >= 0, "fork");
	if (pid == 0) {
		close(ready[0]);
		close(done[1]);
		check(mutex_lock(a) == 0 && mutex_lock(b) == 0, "child locks");
		check(close(a) == 0, "owner closes a");
		check(write(ready[1], &token, 1) == 1, "signal parent");
		check(read(done[0], &token, 1) == 1, "wait for parent");
		exit(0);  // still owns b
	}
	close(ready[1]);
	close(done[0]);
	check(read(ready[0], &token, 1) == 1, "wait for child");
	check(mutex_lock(a) == 0, "acquire a while child is alive");
	check(mutex_unlock(a) == 0, "release a");
	check(write(done[1], &token, 1) == 1, "let child exit");
	check(mutex_lock(b) == 0, "acquire b after owner's exit");
	check(mutex_unlock(b) == 0, "release b");
	wait_child(pid);
	close(ready[0]);
	close(done[1]);
	check(close(a) == 0 && close(b) == 0, "close parent descriptors");
	printf("OK: owner close and exit release inherited mutexes\n");
}

static void
test_debug(void)
{
	int fds[3];
	int ok = 1;
	check(mutex_debug(1) == 0, "enable mutex debug");
	for (int i = 0; i < 3; i++) {
		fds[i] = mutex();
		if (fds[i] < 0) ok = 0;
	}
	for (int i = 0; i < 3; i++) {
		if (fds[i] >= 0 && close(fds[i]) < 0) ok = 0;
	}
	check(mutex_debug(0) == 0, "disable mutex debug");
	check(ok, "create and close three mutexes");
	printf("OK: created and closed three mutexes with kernel tracing\n");
}

int
main(void)
{
	test_debug();
	test_io();
	test_nonowner();
	test_owner();

	// file table leak check
	for (int i = 0; i <= NFILE; i++) {
		int pid = fork();
		check(pid >= 0, "fork");
		if (pid == 0) {
			check(mutex() >= 0, "file slot reused after exit");
			exit(0);
		}
		wait_child(pid);
	}
	printf("OK: exit reclaims unclosed mutex descriptors\n");
	exit(0);
}
