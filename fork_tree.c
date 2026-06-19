#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

int main(void)
{
    printf("Original process: PID = %ld\n", (long)getpid());

    for (int i = 0; i < 3; i++) {
        /* [T1] Every existing process executes this fork() in each loop iteration. */
        pid_t pid = fork();

        if (pid < 0) {
            perror("fork");
            exit(EXIT_FAILURE);
        }

        printf("After fork %d: PID = %ld, PPID = %ld, fork returned = %ld\n",
               i + 1, (long)getpid(), (long)getppid(), (long)pid);
    }

    return 0;
}
