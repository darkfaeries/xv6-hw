#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#define BUF_SIZE 8192

static int
write_all(int fd, const char* buf, size_t len)
{
	size_t pos = 0;
	while (pos < len) {
		ssize_t n = write(fd, buf + pos, len - pos);
		if (n < 0 && errno == EINTR) continue;
		if (n < 0) return -1;
		if (n == 0) {
			errno = EIO;
			return -1;
		}
		pos += (size_t)n;
	}
	return 0;
}

static int
write_args(int fd, int argc, char* argv[])
{
	char buf[BUF_SIZE];
	size_t used = 0;

	for (int i = 1; i < argc; i++) {
		size_t len = strlen(argv[i]);
		for (size_t j = 0; j <= len; j++) {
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

static int
copy_to_stdout(int fd)
{
	char buf[BUF_SIZE];
	for (;;) {
		ssize_t n = read(fd, buf, sizeof(buf));
		if (n == 0) return 0;
		if (n < 0 && errno == EINTR) continue;
		if (n < 0) {
			perror("pipe_wc: read");
			return 1;
		}
		if (write_all(STDOUT_FILENO, buf, (size_t)n) < 0) {
			perror("pipe_wc: stdout");
			return 1;
		}
	}
}

int
main(int argc, char* argv[])
{
	if (signal(SIGPIPE, SIG_IGN) == SIG_ERR) {
		perror("pipe_wc: signal");
		return 1;
	}

	int pipefd[2];
	if (pipe(pipefd) < 0) {
		perror("pipe_wc: pipe");
		return 1;
	}

	pid_t pid = fork();
	if (pid < 0) {
		perror("pipe_wc: fork");
		return 1;
	}
	if (pid == 0) {
		if (close(pipefd[1]) < 0) {
			perror("pipe_wc: close write end");
			_exit(1);
		}
		int status = copy_to_stdout(pipefd[0]);
		if (close(pipefd[0]) < 0) {
			perror("pipe_wc: close read end");
			status = 1;
		}
		if (close(STDOUT_FILENO) < 0) {
			perror("pipe_wc: close stdout");
			status = 1;
		}
		_exit(status);
	}

	int status = 0;
	if (close(pipefd[0]) < 0) {
		perror("pipe_wc: close read end");
		status = 1;
	} else if (write_args(pipefd[1], argc, argv) < 0) {
		perror("pipe_wc: write arguments");
		status = 1;
	}
	if (close(pipefd[1]) < 0) {
		perror("pipe_wc: close write end");
		status = 1;
	}

	int child_status;
	pid_t waited;
	do {
		waited = waitpid(pid, &child_status, 0);
	} while (waited < 0 && errno == EINTR);
	if (waited < 0) {
		perror("pipe_wc: waitpid");
		return 1;
	}
	if (!WIFEXITED(child_status) || WEXITSTATUS(child_status) != 0) status = 1;
	return status;
}
