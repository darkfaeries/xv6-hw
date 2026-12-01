#include "kernel/types.h"
#include "user/user.h"

// fd - mutex descriptor; don't use mutex if -1
static void
print_args(int fd, int argc, char* argv[])
{
	int pid = getpid();
	for (int i = 1; i < argc; i++) {
		for (char* p = argv[i]; *p; p++) {
			if (fd >= 0 && mutex_lock(fd) < 0) {
				fprintf(2, "mutex_lock failed\n");
				exit(1);
			}
            char ch[] = {*p, 0};
            printf("%d: arg %d, char '%s'\n", pid, i, ch);
			if (fd >= 0 && mutex_unlock(fd) < 0) {
				fprintf(2, "mutex_unlock failed\n");
				exit(1);
			}
		}
	}
}

int
main(int argc, char* argv[])
{
	if (argc < 2) {
		fprintf(2, "usage: mutex_mix_test arg ...\n");
		exit(1);
	}

	int fd = mutex();
	int done[2];
	if (fd < 0 || mutex_lock(fd) < 0 || pipe(done) < 0) {
		fprintf(2, "cannot set up test\n");
		exit(1);
	}

	printf("without mutex\n");
	int pid = fork();
	if (pid < 0) {
		fprintf(2, "fork failed\n");
		exit(1);
	}
	print_args(-1, argc, argv);

	// 
	if (pid == 0) {
		close(done[0]);
		close(done[1]);
	} else {
		char c;
		close(done[1]);
		if (read(done[0], &c, 1) != 0) exit(1);
		close(done[0]);
		printf("with mutex\n");
		if (mutex_unlock(fd) < 0) exit(1);
	}

	print_args(fd, argc, argv);
	if (close(fd) < 0) exit(1);
	if (pid == 0) exit(0);

	int status;
	if (wait(&status) != pid || status != 0) {
		fprintf(2, "child failed\n");
		exit(1);
	}
	exit(0);
}
