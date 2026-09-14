#include "../include/snoop.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/ptrace.h>
#include <sys/wait.h>
#include <sys/user.h>
#include <time.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <string.h>

#define MAX_SYSCALLS 400

static const char* syscall_names(int syscallNo) {
    char* str = malloc(sizeof(char)*16);
    snprintf(str, 16, "syscall_%d", syscallNo);
    switch(syscallNo) {
        case 0: return "read";
        case 1: return "write";
        case 2: return "open";
        case 3: return "close";
        case 4: return "stat";
        case 5: return "fstat";
        case 8: return "lseek";
        case 35: return "nanosleep";
        case 39: return "getpid";
        case 57: return "fork";
        case 59: return "execve";
        case 60: return "exit";
        case 230: return "clock_nanosleep";
        default: return str;
    }
};

typedef struct {
    int syscall_num;
    int count;
    double total_time;
    int first_order;
} SyscallStat;

static SyscallStat stats[MAX_SYSCALLS];
static int first_order_counter = 0;

static double get_time_diff(struct timespec* start, struct timespec* end) {
    return (end->tv_sec - start->tv_sec) + (end->tv_nsec - start->tv_nsec) / 1e9;
}

static int compare_stats(const void* a, const void* b) {
    SyscallStat* s1 = (SyscallStat*)a;
    SyscallStat* s2 = (SyscallStat*)b;
    if(s1->count != s2->count) {
        return s2->count - s1->count;
    }
    return s1->first_order - s2->first_order;
}

void processSnoop(int argc, char** argv) {
    if(argc < 2) {
        printf("snoop: invalid syntax\n");
        return;
    }

    int attach_pid = -1;
    char** cmd_args = NULL;

    if(strcmp(argv[1], "-p") == 0) {
        if(argc < 3) {
            printf("snoop: invalid syntax\n");
            return;
        }
        attach_pid = atoi(argv[2]);
    } else cmd_args = &argv[1];

    memset(stats, 0, sizeof(stats));
    for(int i=0; i<MAX_SYSCALLS; i++) {
        stats[i].syscall_num = i;
        stats[i].first_order = -1;
    }
    first_order_counter = 0;

    int pipefds[2] = {-1, -1};
    pid_t child_pid;
    
    if(attach_pid != -1) {
        if(ptrace(PTRACE_ATTACH, attach_pid, NULL, NULL) == -1) {
            printf("snoop: no such process\n");
            return;
        }
        child_pid = attach_pid;
        waitpid(child_pid, NULL, 0); // Wait for it to stop on attach
    } else {
        if(pipe(pipefds) == 0) {
            fcntl(pipefds[0], F_SETFD, FD_CLOEXEC);
            fcntl(pipefds[1], F_SETFD, FD_CLOEXEC);
        }
        
        child_pid = fork();
        if(child_pid == 0) {
            ptrace(PTRACE_TRACEME, 0, NULL, NULL);
            kill(getpid(), SIGSTOP);
            execvp(cmd_args[0], cmd_args);
            int err = errno;
            if(pipefds[1] != -1) {
                write(pipefds[1], &err, sizeof(err));
            }
            printf("snoop: command not found\n");
            exit(1);
        }
        int status;
        waitpid(child_pid, &status, 0); // Wait for SIGSTOP
    }

    // Set TRACESYSGOOD
    ptrace(PTRACE_SETOPTIONS, child_pid, 0, PTRACE_O_TRACESYSGOOD);

    int in_syscall = 0;
    long current_syscall = -1;
    struct timespec start_time, end_time;

    int inject_sig = 0;
    while(1) {
        if(ptrace(PTRACE_SYSCALL, child_pid, 0, inject_sig) == -1) break;
        inject_sig = 0;

        int status;
        waitpid(child_pid, &status, 0);
        
        if(WIFEXITED(status) || WIFSIGNALED(status)) break;

        if(WIFSTOPPED(status)) {
            int sig = WSTOPSIG(status);
            if(sig != (SIGTRAP | 0x80)) {
                // Not a syscall trap, deliver signal and continue
                // If it's just SIGTRAP (e.g. from execve), don't inject it back
                inject_sig = (sig == SIGTRAP) ? 0 : sig;
                continue;
            }
        }

        struct user_regs_struct regs;
        if(ptrace(PTRACE_GETREGS, child_pid, NULL, &regs) == -1) break;

        long orig_rax = regs.orig_rax;

        if(!in_syscall) {
            // Entry
            current_syscall = orig_rax;
            clock_gettime(CLOCK_MONOTONIC, &start_time);
            in_syscall = 1;
        } else {
            // Exit
            clock_gettime(CLOCK_MONOTONIC, &end_time);
            double diff = get_time_diff(&start_time, &end_time);
            
            if(current_syscall >= 0 && current_syscall < MAX_SYSCALLS) {
                stats[current_syscall].count++;
                stats[current_syscall].total_time += diff;
                if(stats[current_syscall].first_order == -1) {
                    stats[current_syscall].first_order = first_order_counter++;
                }
            }
            in_syscall = 0;
        }
    }

    if(attach_pid == -1 && pipefds[0] != -1) {
        fcntl(pipefds[0], F_SETFL, O_NONBLOCK);
        int err;
        if(read(pipefds[0], &err, sizeof(err)) > 0) {
            // execvp failed, don't print table
            close(pipefds[0]);
            close(pipefds[1]);
            return;
        }
        close(pipefds[0]);
        close(pipefds[1]);
    }

    qsort(stats, MAX_SYSCALLS, sizeof(SyscallStat), compare_stats);

    printf("%-20s %-10s %-10s\n", "syscall", "calls", "time");
    for(int i=0; i<MAX_SYSCALLS; i++) {
        if(stats[i].count > 0) {
            const char* name = (stats[i].syscall_num < MAX_SYSCALLS && syscall_names(stats[i].syscall_num)) ? syscall_names(stats[i].syscall_num) : NULL;
            char unknown[32];
            if(!name) {
                snprintf(unknown, sizeof(unknown), "syscall_%d", stats[i].syscall_num);
                name = unknown;
            }
            char time_str[32];
            snprintf(time_str, sizeof(time_str), "%.3fs", stats[i].total_time);
            printf("%-20s %-10d %-10s\n", name, stats[i].count, time_str);
        }
    }
}
