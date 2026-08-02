#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

int
main(int argc, char* argv[])
{
	if (argc <= 1) {
		printf("please specify mode (1 or 2, see more in proc.c)\n");
		exit(1);
	}

	// mode == 1 - wait for child to return (10 seconds)
	// mode == 2 - kill child after 1 second delay

	int mode = atoi(argv[1]);
	if (mode != 1 && mode != 2) {
		printf("invalid mode. valid options are 1 or 2\n");
		exit(2);
	}

	int pid = fork();
	if (pid > 0) {

		printf("parent pid: %d\n", getpid());
		printf("child pid: %d\n", pid);
		
		int cexitcode, cpid;
		if (mode == 1) {
			cpid = wait(&cexitcode);
			printf("child with pid = %d ended\n", cpid);
			printf("child exit code: %d\n", cexitcode);
			exit(0);
		}
		else {
			kill(pid);
			cpid = wait(&cexitcode);
			printf("child with pid = %d killed\n", cpid);
			printf("child exit code: %d\n", cexitcode);
			exit(0);
		}
	}
	else if (pid == 0) {
		sleep(50);
		exit(0);
	}
	else {
		printf("fork failed. aborting\n");
		exit(3);
	}

	printf("%d\n", mode);
	exit(0);
}