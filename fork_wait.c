#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/wait.h>

int main(void)
{
    pid_t pid = fork();

    if (pid < 0) {
        perror("fork");
        exit(EXIT_FAILURE);
    }

    if (pid == 0) {
        /* [W1] Child prints first and then exits. */
        printf("This is the child process. PID = %ld, Parent PID = %ld\n",
               (long)getpid(), (long)getppid());
        exit(EXIT_SUCCESS);
    } else {
        int status;

        /* [W2] Parent waits specifically for this child before printing. */
        if (waitpid(pid, &status, 0) < 0) {
            perror("waitpid");
            exit(EXIT_FAILURE);
        }

        printf("This is the parent process. PID = %ld, Child PID = %ld\n",
               (long)getpid(), (long)pid);
    }

    return 0;
}
