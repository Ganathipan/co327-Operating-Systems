#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

int main(int argc, char *argv[])
{
    if (argc != 2) {
        fprintf(stderr, "Usage: %s <path>\n", argv[0]);
        return EXIT_FAILURE;
    }

    /* [E1] Replace this process image with /bin/ls. */
    execl("/bin/ls", "ls", "-l", argv[1], (char *)NULL);

    /* [E2] This part runs only if execl() fails. */
    perror("execl");
    puts("Program ls has terminated only because exec failed.");
    return EXIT_FAILURE;
}
