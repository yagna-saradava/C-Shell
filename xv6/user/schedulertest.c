#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

void compute_heavy(int n) {
    int st = uptime();
    volatile int x = 0;
    while(uptime() - st < n) x++;
}

int main(int argc, char *argv[]) {
    int pid;

    // P1, P2, P3: LONG CPU-bound jobs (occupy all 3 CPUs)
    for(int i=0; i<3; i++) {
        pid = fork();
        if(pid == 0){
            compute_heavy(100);
            exit(0);
        }
    }

    // P4, P5: SHORT CPU-bound jobs
    for(int i=0; i<2; i++) {
        pid = fork();
        if(pid == 0){
            compute_heavy(10);
            exit(0);
        }
    }

    // Parent waits for all children
    for(int i=0; i<5; i++) wait(0);
    exit(0);
}