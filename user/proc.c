#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

int
main(int argc, char* argv[])
{
	if (argc != 2) {
		printf("please specify mode (1 or 2, see more in proc.c)\n");
		exit(1);
	}

	// mode == 1 - wait for the child to finish
	// mode == 2 - kill the child, then wait for it

	int mode = argv[1][0] - '0';
	if ((mode != 1 && mode != 2) || argv[1][1] != '\0') {
		printf("invalid mode. valid options are 1 or 2\n");
		exit(2);
	}

	int pid = fork();
	if (pid > 0) {

		printf("parent pid: %d\n", getpid());
		printf("child pid: %d\n", pid);

        // mode 2: kill immediately

		if (mode == 2 && kill(pid) < 0) {
			fprintf(2, "kill failed. aborting\n");
			exit(4);
		}

        // both modes: wait and report

		int cexitcode;
		int cpid = wait(&cexitcode);
		if (cpid < 0) {
			fprintf(2, "wait failed. aborting\n");
			exit(5);
		}
		printf("child with pid = %d ended\n", cpid);
		printf("child exit code: %d\n", cexitcode);
		exit(0);
	}
	else if (pid == 0) {
		sleep(50);
		exit(1);
	}
	else {
		printf("fork failed. aborting\n");
		exit(3);
	}
}
