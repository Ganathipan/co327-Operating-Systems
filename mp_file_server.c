#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#define DEFAULT_PORT 12345
#define BACKLOG 5
#define BUF_SIZE 4096
#define PATH_SIZE 1024

static int listenfd = -1;

static void sigchld_handler(int signo)
{
    (void)signo;
    int saved_errno = errno;

    /* [S7] Reap all finished children so they do not become zombies. */
    while (waitpid(-1, NULL, WNOHANG) > 0) {
    }

    errno = saved_errno;
}

static void sigint_handler(int signo)
{
    (void)signo;

    /* [S8] Close listening socket when server is interrupted with Ctrl+C. */
    if (listenfd >= 0) {
        close(listenfd);
    }

    const char msg[] = "\nServer shutting down.\n";
    write(STDERR_FILENO, msg, sizeof(msg) - 1);
    _exit(0);
}

static void install_signal_handlers(void)
{
    struct sigaction sa_child;
    memset(&sa_child, 0, sizeof(sa_child));
    sa_child.sa_handler = sigchld_handler;
    sigemptyset(&sa_child.sa_mask);
    sa_child.sa_flags = SA_RESTART;

    if (sigaction(SIGCHLD, &sa_child, NULL) < 0) {
        perror("sigaction SIGCHLD");
        exit(EXIT_FAILURE);
    }

    struct sigaction sa_int;
    memset(&sa_int, 0, sizeof(sa_int));
    sa_int.sa_handler = sigint_handler;
    sigemptyset(&sa_int.sa_mask);

    if (sigaction(SIGINT, &sa_int, NULL) < 0) {
        perror("sigaction SIGINT");
        exit(EXIT_FAILURE);
    }
}

static ssize_t read_line(int fd, char *buf, size_t max_len)
{
    size_t i = 0;

    while (i + 1 < max_len) {
        char c;
        ssize_t n = read(fd, &c, 1);

        if (n == 0) {
            break;
        }
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            return -1;
        }

        if (c == '\n') {
            break;
        }
        if (c != '\r') {
            buf[i++] = c;
        }
    }

    buf[i] = '\0';
    return (ssize_t)i;
}

static int send_all(int fd, const char *buf, size_t len)
{
    size_t sent = 0;

    while (sent < len) {
        ssize_t n = write(fd, buf + sent, len - sent);

        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            return -1;
        }

        sent += (size_t)n;
    }

    return 0;
}

static void handle_client(int clientfd)
{
    char path[PATH_SIZE];
    char buffer[BUF_SIZE];

    /* [S5] The client sends one line: the path of the file it wants. */
    ssize_t path_len = read_line(clientfd, path, sizeof(path));
    if (path_len <= 0) {
        send_all(clientfd, "ERROR: no file path received\n", 29);
        return;
    }

    printf("Child PID %ld handling file request: %s\n", (long)getpid(), path);

    int filefd = open(path, O_RDONLY);
    if (filefd < 0) {
        snprintf(buffer, sizeof(buffer), "ERROR: cannot open '%s': %s\n", path, strerror(errno));
        send_all(clientfd, buffer, strlen(buffer));
        return;
    }

    send_all(clientfd, "OK\n", 3);

    /* [S6] Read from the requested file and write the contents to the client socket. */
    while (1) {
        ssize_t n = read(filefd, buffer, sizeof(buffer));

        if (n == 0) {
            break;
        }
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            snprintf(buffer, sizeof(buffer), "\nERROR: read failed: %s\n", strerror(errno));
            send_all(clientfd, buffer, strlen(buffer));
            break;
        }

        if (send_all(clientfd, buffer, (size_t)n) < 0) {
            break;
        }
    }

    close(filefd);
}

int main(int argc, char *argv[])
{
    int port = DEFAULT_PORT;

    if (argc == 2) {
        port = atoi(argv[1]);
        if (port <= 0 || port > 65535) {
            fprintf(stderr, "Invalid port number\n");
            return EXIT_FAILURE;
        }
    }

    install_signal_handlers();

    /* [S1] Create a TCP socket. */
    listenfd = socket(AF_INET, SOCK_STREAM, 0);
    if (listenfd < 0) {
        perror("socket");
        exit(EXIT_FAILURE);
    }

    /* [S2] Allow quick restart after the server stops. */
    int yes = 1;
    if (setsockopt(listenfd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes)) < 0) {
        perror("setsockopt SO_REUSEADDR");
        close(listenfd);
        exit(EXIT_FAILURE);
    }

    struct sockaddr_in serv_addr;
    memset(&serv_addr, 0, sizeof(serv_addr));
    serv_addr.sin_family = AF_INET;
    serv_addr.sin_addr.s_addr = htonl(INADDR_ANY);
    serv_addr.sin_port = htons((uint16_t)port);

    if (bind(listenfd, (struct sockaddr *)&serv_addr, sizeof(serv_addr)) < 0) {
        perror("bind");
        close(listenfd);
        exit(EXIT_FAILURE);
    }

    if (listen(listenfd, BACKLOG) < 0) {
        perror("listen");
        close(listenfd);
        exit(EXIT_FAILURE);
    }

    printf("Multiprocess file server listening on port %d\n", port);

    while (1) {
        struct sockaddr_in cli_addr;
        socklen_t cli_len = sizeof(cli_addr);

        /* [S3] Parent waits for a new client connection. */
        int clientfd = accept(listenfd, (struct sockaddr *)&cli_addr, &cli_len);
        if (clientfd < 0) {
            if (errno == EINTR) {
                continue;
            }
            perror("accept");
            continue;
        }

        char client_ip[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &cli_addr.sin_addr, client_ip, sizeof(client_ip));
        printf("Accepted connection from %s:%d\n", client_ip, ntohs(cli_addr.sin_port));

        /* [S4] Fork a child so this client is handled concurrently. */
        pid_t pid = fork();
        if (pid < 0) {
            perror("fork");
            close(clientfd);
            continue;
        }

        if (pid == 0) {
            close(listenfd);
            handle_client(clientfd);
            close(clientfd);
            _exit(EXIT_SUCCESS);
        } else {
            close(clientfd);
        }
    }
}
