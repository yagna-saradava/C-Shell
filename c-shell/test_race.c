#include <stdio.h>
#include <unistd.h>
#include <signal.h>
#include <sys/wait.h>
#include <stdlib.h>

void handler(int sig) {
    int s;
    waitpid(-1, &s, WNOHANG);
    printf("Reaped in handler!\n");
}

int main() {
    signal(SIGCHLD, handler);
    int pid = fork();
    if(pid == 0) {
        exit(0);
    } else {
        sleep(1);
        printf("Added job %d\n", pid);
    }
    sleep(1);
}
