#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

int main(void)
{
    pid_t pid;

    /* [F1] fork() creates a child process. After this line, both parent and child continue. */
    pid = fork();

    /* [F2] fork() returns -1 only if the child process could not be created. */
    if (pid < 0) {
        perror("fork");
        exit(EXIT_FAILURE);
    }

    /* [F3] In the child process, fork() returns 0. */
    if (pid == 0) {
        printf("This is the child process. PID = %ld, Parent PID = %ld\n",
               (long)getpid(), (long)getppid());
    }
    /* [F4] In the parent process, fork() returns the PID of the child. */
    else {
        printf("This is the parent process. PID = %ld, Child PID = %ld\n",
               (long)getpid(), (long)pid);
    }

    return 0;
}
