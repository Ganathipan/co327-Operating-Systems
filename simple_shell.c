#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>

#define MAX_LINE 1024
#define MAX_ARGS 64

static int parse_line(char *line, char *args[])
{
    int count = 0;
    char *token = strtok(line, " \t\n");

    while (token != NULL && count < MAX_ARGS - 1) {
        args[count++] = token;
        token = strtok(NULL, " \t\n");
    }

    args[count] = NULL;
    return count;
}

int main(void)
{
    char line[MAX_LINE];
    char *args[MAX_ARGS];

    while (1) {
        printf("mysh> ");
        fflush(stdout);

        /* [SH1] Read one command line from the user. */
        if (fgets(line, sizeof(line), stdin) == NULL) {
            putchar('\n');
            break;
        }

        /* [SH2] Split the command line into command + arguments. */
        int argc = parse_line(line, args);
        if (argc == 0) {
            continue;
        }

        if (strcmp(args[0], "exit") == 0) {
            break;
        }

        /* [SH3] Create a child process to run the command. */
        pid_t pid = fork();
        if (pid < 0) {
            perror("fork");
            continue;
        }

        if (pid == 0) {
            /* [SH4] Child replaces itself with the requested program. */
            execvp(args[0], args);
            perror("execvp");
            _exit(127);
        } else {
            int status;

            /* [SH5] Parent waits so the next prompt appears only after command finishes. */
            if (waitpid(pid, &status, 0) < 0) {
                perror("waitpid");
            }
        }
    }

    return 0;
}
