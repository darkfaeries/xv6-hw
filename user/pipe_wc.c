#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

#define BUF_SIZE 64

static int
write_all(int fd, const char* buf, int len)
{
	int pos = 0;
	while (pos < len) {
		int n = write(fd, buf + pos, len - pos);
		if (n <= 0) return -1;
		pos += n;
	}
	return 0;
}

static int
write_args(int fd, int argc, char* argv[])
{
	char buf[BUF_SIZE];
	int used = 0;

	for (int i = 1; i < argc; i++) {
		int len = strlen(argv[i]);
		for (int j = 0; j <= len; j++) {
			// print \n after every argument
			buf[used++] = j == len ? '\n' : argv[i][j];
			if (used == BUF_SIZE) {
				if (write_all(fd, buf, used) < 0) return -1;
				used = 0;
			}
		}
	}
	return write_all(fd, buf, used);
}

int
main(int argc, char* argv[])
{
	int pipefd[2];
	if (pipe(pipefd) < 0) {
		fprintf(2, "pipe_wc: pipe failed\n");
		exit(1);
	}

	int pid = fork();
	if (pid < 0) {
		fprintf(2, "pipe_wc: fork failed\n");
		exit(1);
	}
	if (pid == 0) {
		if (close(pipefd[1]) < 0) {
			fprintf(2, "pipe_wc: closing write end failed\n");
			exit(1);
		}
		if (pipefd[0] != 0) {
			if (close(0) < 0 || dup(pipefd[0]) != 0 || close(pipefd[0]) < 0) {
				fprintf(2, "pipe_wc: redirecting stdin failed\n");
				exit(1);
			}
		}

		char* wc_argv[] = {"/wc", 0};
		exec("/wc", wc_argv);
		fprintf(2, "pipe_wc: exec /wc failed\n");
		exit(1);
	}

	int status = 0;
	if (close(pipefd[0]) < 0) {
		fprintf(2, "pipe_wc: closing read end failed\n");
		status = 1;
	} else if (write_args(pipefd[1], argc, argv) < 0) {
		fprintf(2, "pipe_wc: writing arguments failed\n");
		status = 1;
	}

	if (close(pipefd[1]) < 0) {
		fprintf(2, "pipe_wc: closing write end failed\n");
		exit(1);
	}

	int child_status;
	if (wait(&child_status) < 0) {
		fprintf(2, "pipe_wc: wait failed\n");
		exit(1);
	}
	if (child_status != 0) status = 1;
	exit(status);
}
