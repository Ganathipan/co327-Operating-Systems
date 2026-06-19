# CO327 Lab 01 - Multiprocessing: Completed Lab Explanation and Code

## Lab Goal

This lab explains how UNIX/Linux uses **processes** to run programs concurrently, and how a server can handle multiple clients at the same time using **multiprocessing**. The lab moves from basic process inspection to `fork()`, `wait()`, `exec()`, and finally a multiprocess TCP file server.

The core idea is:

> A normal iterative server handles one client at a time. A multiprocess server uses `fork()` so that each connected client is handled by a separate child process while the parent continues accepting new clients.

---

## Files Included in This Markdown

| Section | Program / Command | Purpose |
|---|---|---|
| Exercise 1 | `top`, `ps` | View active processes and identify PID 1 |
| Exercise 2 | `fork_basic.c`, `fork_tree.c` | Understand how `fork()` creates child processes |
| Exercise 3 | `fork_wait.c` | Use `waitpid()` so parent waits for child |
| Exercise 4 | `exec_ls.c`, `simple_shell.c` | Replace process image using `exec()` and build a mini shell |
| Exercise 5 | `mp_file_server.c` | Build a multiprocess server that sends requested file contents |

---

# 1. Processes

## Theory

A **process** is a running instance of a program. When a program runs, the operating system creates a process table entry for it. That entry stores information such as:

- Process ID, called **PID**
- Parent Process ID, called **PPID**
- Memory information
- Open file descriptors
- CPU usage
- User who owns the process
- Current process state

Every process has a unique PID. The first userspace process has PID 1. On many Linux systems PID 1 is `systemd`. On some WSL systems it may be `init` or `/init`.

---

# Exercise 1 - Viewing Processes

## 1.1 View active processes using `top`

Run:

```bash
top
```

By default, `top` sorts processes by CPU usage.

To sort by memory usage:

```text
Press Shift + M
```

or on some systems:

```text
Press M
```

Useful keys inside `top`:

| Key | Meaning |
|---|---|
| `Shift + M` | Sort by memory usage |
| `Shift + P` | Sort by CPU usage |
| `q` | Quit `top` |

## 1.2 View processes using `ps`

The lab asks to use `ps` with `-a`, `-x`, `-u`, and `-w`.

Run:

```bash
ps -axuw
```

or equivalently on many Linux systems:

```bash
ps auxw
```

Meaning of options:

| Option | Meaning |
|---|---|
| `-a` | Show processes from all users attached to terminals |
| `-x` | Show processes not attached to terminals |
| `-u` | Show user-oriented format |
| `-w` | Use wide output so long command names are not cut |

To specifically find PID 1:

```bash
ps -p 1 -o pid,ppid,user,comm,args
```

Expected example output:

```text
PID  PPID USER  COMMAND  COMMAND
1    0    root  systemd  /sbin/init
```

## Answer

The process with PID 1 is usually:

```text
systemd
```

However, in WSL or minimal Linux environments it may appear as:

```text
init
```

or:

```text
/init
```

So the correct lab answer should be written based on your actual `ps -p 1` output.

---

# 1.1 Creating a New Process using `fork()`

## Theory

The system call `fork()` creates a new process.

After `fork()` is called, there are two processes:

1. The **parent process**
2. The **child process**

Both continue executing from the line immediately after `fork()`.

The return value of `fork()` tells us which process we are in:

| Return value of `fork()` | Meaning |
|---|---|
| `0` | This process is the child |
| `-1` | Fork failed; no child created |
| positive value | This process is the parent, and the value is the child's PID |

The child can find:

```c
getpid();   // child's own PID
getppid();  // parent's PID
```

The parent gets the child's PID directly from the return value of `fork()`.

## Why is there no `getcpid()`?

There is no simple `getcpid()` system call because a parent can have **many child processes**, not just one. Therefore, there is no single child PID to return. The parent must store the child PID returned by `fork()`, or use functions like `wait()` / `waitpid()` to detect finished children.

---

# Exercise 2.1 - Parent and Child Print Order

## Program: `fork_basic.c`

```c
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

```

## Compile and Run

```bash
gcc -Wall -Wextra -o fork_basic fork_basic.c
./fork_basic
```

Example output 1:

```text
This is the parent process. PID = 14284, Child PID = 14285
This is the child process. PID = 14285, Parent PID = 14284
```

Example output 2:

```text
This is the child process. PID = 14285, Parent PID = 14284
This is the parent process. PID = 14284, Child PID = 14285
```

## Answer

The order is **not always the same**.

Sometimes the parent prints first. Sometimes the child prints first.

This happens because after `fork()`, both processes are ready to run. The operating system scheduler decides which process gets CPU time first. Therefore, the order depends on scheduling and cannot be guaranteed unless we use synchronization such as `wait()`.

## Relevant Code Blocks Explained

### `[F1] fork()` block

```c
pid = fork();
```

This creates a child process. After this line, both the parent and child continue running the same program.

### `[F2] error handling block

```c
if (pid < 0) {
    perror("fork");
    exit(EXIT_FAILURE);
}
```

If `fork()` fails, it returns `-1`. `perror()` prints the system error message.

### `[F3] child block

```c
if (pid == 0) {
    printf("This is the child process...
");
}
```

In the child process, `fork()` returns `0`.

### `[F4] parent block

```c
else {
    printf("This is the parent process...
");
}
```

In the parent process, `fork()` returns the child's PID.

---

# Exercise 2.2 - How Many Children Are Created?

Given program:

```c
int main(void)
{
    for (int i = 0; i < 3; i++)
        fork();
}
```

## Explanation

The important point is that every process created by `fork()` continues the loop and can also call `fork()` in later iterations.

Number of total processes after `n` forks in this pattern:

```text
2^n
```

Here:

```text
n = 3
Total processes = 2^3 = 8
```

Original process = 1

Therefore:

```text
Number of children created = 8 - 1 = 7
```

## Answer

The program creates:

```text
7 child processes
```

and there are:

```text
8 total processes including the original parent
```

## Process Tree Diagram

```text
P0
├── P1   created by P0 at fork i = 0
│   ├── P3   created by P1 at fork i = 1
│   │   └── P7   created by P3 at fork i = 2
│   └── P5   created by P1 at fork i = 2
├── P2   created by P0 at fork i = 1
│   └── P6   created by P2 at fork i = 2
└── P4   created by P0 at fork i = 2
```

## Program to Observe the Process Creation: `fork_tree.c`

```c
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

```

## Compile and Run

```bash
gcc -Wall -Wextra -o fork_tree fork_tree.c
./fork_tree
```

## Relevant Code Block Explained

### `[T1] repeated fork block

```c
for (int i = 0; i < 3; i++) {
    pid_t pid = fork();
}
```

This is why the number of processes doubles in each iteration:

```text
Before loop: 1 process
After fork 1: 2 processes
After fork 2: 4 processes
After fork 3: 8 processes
```

---

# 1.2 Waiting for Children using `wait()` / `waitpid()`

## Theory

The parent and child run independently after `fork()`.

If we need the parent to wait until the child finishes, we use:

```c
wait(NULL);
```

or more specifically:

```c
waitpid(child_pid, &status, 0);
```

`wait()` waits for any child process.

`waitpid()` waits for a specific child process.

A shell uses this idea. When you type:

```bash
ls -l
```

the shell creates a child process to run `ls`, then waits until `ls` finishes before showing the next prompt.

---

# Exercise 3 - Make Parent Print After Child

## Program: `fork_wait.c`

```c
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

```

## Compile and Run

```bash
gcc -Wall -Wextra -o fork_wait fork_wait.c
./fork_wait
```

Expected output:

```text
This is the child process. PID = 15001, Parent PID = 15000
This is the parent process. PID = 15000, Child PID = 15001
```

## Answer

The parent always prints after the child because the parent executes:

```c
waitpid(pid, &status, 0);
```

This blocks the parent until the specific child process finishes.

## Relevant Code Blocks Explained

### `[W1] child block

```c
if (pid == 0) {
    printf("This is the child process...
");
    exit(EXIT_SUCCESS);
}
```

The child prints first and exits.

### `[W2] parent wait block

```c
if (waitpid(pid, &status, 0) < 0) {
    perror("waitpid");
    exit(EXIT_FAILURE);
}
```

The parent waits until the child finishes. Only after that does the parent print its message.

---

# 1.3 Replacing the Process Image using `exec()`

## Theory

`fork()` creates a new process.

`exec()` does **not** create a new process. Instead, it replaces the current process image with another program.

For example:

```c
execl("/bin/ls", "ls", "-l", argv[1], (char *)NULL);
```

This replaces the current program with `/bin/ls`.

After a successful `exec()`, the old program is gone from memory. Therefore, code after `exec()` will not run.

Code after `exec()` runs only if `exec()` fails.

---

# Exercise 4.1 - How Many Times Is the Message Printed?

## Program: `exec_ls.c`

```c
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

```

## Compile and Run

```bash
gcc -Wall -Wextra -o exec_ls exec_ls.c
./exec_ls /tmp
```

## Answer

If `execl()` succeeds, this message:

```text
Program ls has terminated
```

is printed:

```text
0 times
```

Reason: `execl()` replaces the current process with `ls`. The old program no longer continues.

If `execl()` fails, then the code after `execl()` runs. In that case, the message or error block after `execl()` can be printed once.

## Relevant Code Blocks Explained

### `[E1] exec block

```c
execl("/bin/ls", "ls", "-l", argv[1], (char *)NULL);
```

This replaces the current process image with `/bin/ls`.

### `[E2] failure block

```c
perror("execl");
puts("Program ls has terminated only because exec failed.");
```

This block is reached only if `execl()` fails.

---

# Exercise 4.2 - Very Simple Shell

## Required Behavior

The shell must:

1. Repeatedly show a prompt.
2. Read a command from the user.
3. Run the command with arguments.
4. Wait until the command finishes.
5. Prompt again.
6. Exit when the user types `exit`.

## Program: `simple_shell.c`

```c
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

```

## Compile and Run

```bash
gcc -Wall -Wextra -o simple_shell simple_shell.c
./simple_shell
```

Example session:

```text
mysh> ls -l
mysh> pwd
mysh> echo hello
hello
mysh> exit
```

## Shell Algorithm

```text
repeat forever:
    print prompt
    read command line
    split command into arguments
    if command is exit:
        stop shell
    fork a child
    if child:
        exec requested command
    if parent:
        wait for child to finish
```

## Relevant Code Blocks Explained

### `[SH1] reading input

```c
if (fgets(line, sizeof(line), stdin) == NULL) {
    break;
}
```

This reads one full command line from the user.

### `[SH2] parsing arguments

```c
int argc = parse_line(line, args);
```

This splits the line into command and arguments.

Example:

```text
ls -l /tmp
```

becomes:

```text
args[0] = "ls"
args[1] = "-l"
args[2] = "/tmp"
args[3] = NULL
```

### `[SH3] fork block

```c
pid_t pid = fork();
```

This creates a child process to run the command.

### `[SH4] exec block

```c
execvp(args[0], args);
```

The child replaces itself with the requested program.

`execvp()` is useful because it searches the `PATH`. Therefore, the user can type:

```bash
ls
```

instead of:

```bash
/bin/ls
```

### `[SH5] wait block

```c
waitpid(pid, &status, 0);
```

The parent waits until the child command completes before printing the next prompt.

---

# 2. Multiprocess Servers

## Theory

An iterative server handles one client at a time:

```text
accept client 1
serve client 1
accept client 2
serve client 2
```

This is simple but slow for multiple clients.

A multiprocess server works like this:

```text
parent accepts client
parent forks child
child handles that client
parent immediately returns to accept next client
```

So the parent is responsible for accepting new connections, while each child is responsible for serving one client.

## Main Multiprocess Pattern

```c
while (1) {
    newsockfd = accept(sockfd, ...);
    pid = fork();

    if (pid == 0) {
        close(sockfd);
        handle_client(newsockfd);
        exit(0);
    } else {
        close(newsockfd);
    }
}
```

Important idea:

- Child closes the listening socket because it does not accept new clients.
- Parent closes the connected client socket because the child handles that client.
- This avoids unnecessary duplicated file descriptors.

---

# Exercise 5.1 - Two Concurrent Clients using `nc()`

## How to Test

Open three terminals.

### Terminal 1 - Run server

```bash
./mp_file_server 12345
```

### Terminal 2 - Client 1

```bash
nc localhost 12345
```

Then type a file path, for example:

```text
/tmp/file1.txt
```

### Terminal 3 - Client 2

```bash
nc localhost 12345
```

Then type another file path, for example:

```text
/tmp/file2.txt
```

## Expected Observation

Both clients can be connected at the same time. The server accepts each connection and creates a separate child process for each client.

The server output will look similar to:

```text
Multiprocess file server listening on port 12345
Accepted connection from 127.0.0.1:45680
Accepted connection from 127.0.0.1:45682
Child PID 16010 handling file request: /tmp/file1.txt
Child PID 16011 handling file request: /tmp/file2.txt
```

The exact order may vary because multiple processes run concurrently.

---

# Exercise 5.2 - What If Parent Calls `wait()` Inside Server Loop?

## Question

Suppose the parent process calls `wait()` after forking the child.

## Answer

If the parent calls `wait()` immediately after creating the child, the server becomes almost iterative again.

That means:

1. Parent accepts one client.
2. Parent forks a child for that client.
3. Parent waits until that child finishes.
4. Only then parent accepts the next client.

So while one client is being served, other clients may have to wait.

## Why This Is Bad

The main reason for using multiprocessing is to allow the parent to continue accepting clients. Calling blocking `wait()` inside the main accept loop prevents that.

## Correct Approach

Use a `SIGCHLD` handler with non-blocking `waitpid()`:

```c
while (waitpid(-1, NULL, WNOHANG) > 0) {
}
```

This cleans up finished child processes without blocking the parent.

---

# Exercise 5.3 - What Happens If Server Is Terminated While a Client Is Connected?

## Possible Problem

If the server is terminated while clients are connected, some child processes may still exist for a short time. Also, if child processes are not cleaned correctly, they can become zombie processes.

When you try to restart the server, you may also see:

```text
bind: Address already in use
```

This can happen due to leftover socket state or because the port is not immediately reusable.

## Fixes Used in the Final Server

The final server includes two important protections:

### 1. `SO_REUSEADDR`

```c
setsockopt(listenfd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
```

This allows the server to restart on the same port more easily.

### 2. `SIGCHLD` handler

```c
while (waitpid(-1, NULL, WNOHANG) > 0) {
}
```

This cleans up finished child processes so they do not remain as zombies.

The server also has a `SIGINT` handler to close the listening socket when interrupted using `Ctrl+C`.

---

# Exercise 5.4 - Multiprocess File Server

## Requirement

Modify the server so that:

1. Client sends a path to a file.
2. Server checks whether the file exists.
3. If the file exists, server sends the file contents to the client.
4. If the file does not exist, server sends an error message.
5. Server can handle multiple concurrent clients.
6. Two clients can request the same file at the same time.

## Program: `mp_file_server.c`

```c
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

```

## Compile

```bash
gcc -Wall -Wextra -o mp_file_server mp_file_server.c
```

## Prepare Test Files

```bash
echo "This is file one" > /tmp/file1.txt
echo "This is file two" > /tmp/file2.txt
```

## Run Server

```bash
./mp_file_server 12345
```

or use the default port:

```bash
./mp_file_server
```

## Test with One Client

In another terminal:

```bash
printf "/tmp/file1.txt\n" | nc localhost 12345
```

Expected output:

```text
OK
This is file one
```

## Test with Missing File

```bash
printf "/tmp/missing.txt\n" | nc localhost 12345
```

Expected output:

```text
ERROR: cannot open '/tmp/missing.txt': No such file or directory
```

## Test with Two Concurrent Clients

Open two client terminals.

### Client 1

```bash
nc localhost 12345
```

Type:

```text
/tmp/file1.txt
```

### Client 2

```bash
nc localhost 12345
```

Type:

```text
/tmp/file2.txt
```

Both clients should receive the requested file contents.

## Can Two Concurrent Clients Request the Same File?

Yes.

Two clients can request the same file at the same time because:

1. Each client is handled by a separate child process.
2. Each child process calls `open()` separately.
3. Each child gets its own file descriptor.
4. Reading the same file does not modify the file.
5. Each file descriptor has its own independent file offset.

So concurrent read-only access to the same file is safe.

Example:

### Client 1

```bash
printf "/tmp/file1.txt\n" | nc localhost 12345
```

### Client 2

```bash
printf "/tmp/file1.txt\n" | nc localhost 12345
```

Both should receive:

```text
OK
This is file one
```

---

# Important Code Blocks in `mp_file_server.c`

## `[S1] Create TCP socket`

```c
listenfd = socket(AF_INET, SOCK_STREAM, 0);
```

This creates a TCP socket.

- `AF_INET` means IPv4.
- `SOCK_STREAM` means TCP.

---

## `[S2] Allow quick restart`

```c
setsockopt(listenfd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
```

This helps avoid the `Address already in use` problem when restarting the server quickly.

---

## `[S3] Accept client connection`

```c
int clientfd = accept(listenfd, (struct sockaddr *)&cli_addr, &cli_len);
```

`accept()` waits until a client connects. It returns a new connected socket descriptor for that client.

Important difference:

| Socket | Purpose |
|---|---|
| `listenfd` | Used by parent to listen for new clients |
| `clientfd` | Used by child to communicate with one connected client |

---

## `[S4] Fork child for each client`

```c
pid_t pid = fork();
```

After accepting a client, the server forks.

- Child handles the connected client.
- Parent returns to accept more clients.

This is the main concurrency mechanism.

---

## Child process section

```c
if (pid == 0) {
    close(listenfd);
    handle_client(clientfd);
    close(clientfd);
    _exit(EXIT_SUCCESS);
}
```

The child closes `listenfd` because it does not need to accept new clients.

Then it calls:

```c
handle_client(clientfd);
```

After serving the client, it closes the client socket and exits.

---

## Parent process section

```c
else {
    close(clientfd);
}
```

The parent closes `clientfd` because the child is responsible for talking to that client.

The parent then continues the loop and accepts more clients.

---

## `[S5] Read file path from client`

```c
ssize_t path_len = read_line(clientfd, path, sizeof(path));
```

The client sends a file path as one line of text.

Example sent by client:

```text
/tmp/file1.txt
```

The server reads this path and stores it in `path`.

---

## Opening the requested file

```c
int filefd = open(path, O_RDONLY);
```

The server opens the requested file in read-only mode.

If this fails, it sends an error message to the client:

```c
ERROR: cannot open '/tmp/missing.txt': No such file or directory
```

---

## `[S6] Send file contents to client`

```c
while (1) {
    ssize_t n = read(filefd, buffer, sizeof(buffer));
    if (n == 0) {
        break;
    }
    send_all(clientfd, buffer, (size_t)n);
}
```

This repeatedly reads blocks from the file and sends them to the client socket.

The server does not need to load the entire file into memory. It sends the file in chunks.

---

## `[S7] Clean up child processes`

```c
while (waitpid(-1, NULL, WNOHANG) > 0) {
}
```

This is inside the `SIGCHLD` handler.

When a child process exits, the parent receives a `SIGCHLD` signal. The handler calls `waitpid()` in non-blocking mode to remove finished child processes from the process table.

This prevents zombie processes.

---

## `[S8] Handle server termination`

```c
if (listenfd >= 0) {
    close(listenfd);
}
```

When the server is interrupted with `Ctrl+C`, it closes the listening socket before exiting.

---

# Summary of Lab Answers

| Exercise | Final Answer |
|---|---|
| Exercise 1 | Use `top` and `ps -axuw`; PID 1 is usually `systemd`, but may be `init` or `/init` depending on system |
| Exercise 2.1 | Parent/child print order is not guaranteed; scheduler decides |
| Exercise 2.2 | `fork()` inside a loop of 3 iterations creates 8 total processes, so 7 children |
| Exercise 3 | Use `waitpid()` in parent so parent prints after child |
| Exercise 4.1 | Message after successful `exec()` prints 0 times |
| Exercise 4.2 | Simple shell uses `fgets()` -> parse -> `fork()` -> child `execvp()` -> parent `waitpid()` |
| Exercise 5.1 | Two `nc()` clients can connect concurrently because each client gets a child process |
| Exercise 5.2 | If parent calls blocking `wait()` inside loop, server becomes almost iterative |
| Exercise 5.3 | Termination can leave child/socket cleanup issues; use signal handling and `SO_REUSEADDR` |
| Exercise 5.4 | File server sends contents of requested file; two clients can request same file concurrently |

---

# Final Compile Commands

```bash
gcc -Wall -Wextra -o fork_basic fork_basic.c
gcc -Wall -Wextra -o fork_tree fork_tree.c
gcc -Wall -Wextra -o fork_wait fork_wait.c
gcc -Wall -Wextra -o exec_ls exec_ls.c
gcc -Wall -Wextra -o simple_shell simple_shell.c
gcc -Wall -Wextra -o mp_file_server mp_file_server.c
```

# Final Run Commands

```bash
./fork_basic
./fork_tree
./fork_wait
./exec_ls /tmp
./simple_shell
./mp_file_server 12345
```

# `nc()` Testing Commands

```bash
printf "/tmp/file1.txt\n" | nc localhost 12345
printf "/tmp/file2.txt\n" | nc localhost 12345
printf "/tmp/file1.txt\n" | nc localhost 12345
```

---

# Key Takeaway

This lab shows how UNIX multiprocessing works from the operating system level to the server level. `fork()` creates new processes, `wait()` synchronizes parent and child, `exec()` runs another program inside a process, and a multiprocess server combines these ideas to serve multiple clients concurrently.
