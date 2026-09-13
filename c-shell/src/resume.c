#include "../include/resume.h"
#include "../include/backgroundExec.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <unistd.h>
#include <sys/wait.h>

volatile int resume_timeout_triggered = 0;
pid_t resume_timeout_pgid = -1;

static void resumeAlarmHandler(int sig) {
    if(resume_timeout_pgid != -1) {
        kill(-resume_timeout_pgid, SIGTERM);
        resume_timeout_triggered = 1;
    }
}

void processResume(int argc, char** argv) {
    if(argc < 3) {
        printf("resume: invalid syntax\n");
        return;
    }
    
    if(argv[1][0] != '%') {
        printf("resume: invalid syntax\n");
        return;
    }
    
    int jobNumber = atoi(argv[1] + 1);
    int isBg = 0;
    int timeout = 0;
    
    if(strcmp(argv[2], "bg") == 0) {
        isBg = 1;
        if(argc > 3) {
            printf("resume: invalid syntax\n");
            return;
        }
    } else if(strcmp(argv[2], "fg") == 0) {
        isBg = 0;
        if(argc == 5 && strcmp(argv[3], "--timeout") == 0) {
            timeout = atoi(argv[4]);
            if(timeout <= 0) {
                printf("resume: invalid syntax\n");
                return;
            }
        } else if(argc > 3) {
            printf("resume: invalid syntax\n");
            return;
        }
    } else {
        printf("resume: invalid syntax\n");
        return;
    }
    
    Job* job = getJobByNumber(jobNumber);
    if(!job) {
        printf("resume: no such job\n");
        return;
    }
    
    // Mark all processes in the job as running
    for(int i = 0; i < job->numProcs; i++) {
        if(job->procs[i].state == 1) job->procs[i].state = 0; 
    }
    
    if(isBg) {
        printf("[%d] + Running    %s\n", job->jobNumber, job->fullCmdName);
        // Send SIGCONT to the process group to wake them up in background
        kill(-job->pgid, SIGCONT);
        return;
    }
    
    // FG mode
    printf("%s\n", job->fullCmdName);
    
    // Give the terminal to the job then wake it up! Otherwise it wakes up, tries to read STDIN, and immediately gets SIGTTIN and stops again.
    tcsetpgrp(STDIN_FILENO, job->pgid);
    
    // Send SIGCONT to the process group to wake them up in foreground
    kill(-job->pgid, SIGCONT);
    
    struct sigaction sa, old_sa;
    if(timeout > 0) {
        resume_timeout_triggered = 0;
        resume_timeout_pgid = job->pgid;
        sa.sa_handler = resumeAlarmHandler;
        sigemptyset(&sa.sa_mask);
        sa.sa_flags = 0;
        sigaction(SIGALRM, &sa, &old_sa);
        alarm(timeout);
    }
    
    sigset_t mask, oldMask;
    sigemptyset(&mask);
    sigaddset(&mask, SIGCHLD);
    sigaddset(&mask, SIGALRM);
    sigprocmask(SIG_BLOCK, &mask, &oldMask);
    
    while(1) {
        job = getJobByNumber(jobNumber);
        if(!job) break; // job was removed or timed out
        
        int allStoppedOrExited = 1;
        for(int i = 0; i < job->numProcs; i++) {
            if(job->procs[i].state == 0) {
                allStoppedOrExited = 0;
                break;
            }
        }
        
        if(allStoppedOrExited) break;
        if(resume_timeout_triggered) break;
        
        sigsuspend(&oldMask);
    }
    
    sigprocmask(SIG_SETMASK, &oldMask, NULL);
    
    if(timeout > 0) {
        alarm(0);
        sigaction(SIGALRM, &old_sa, NULL);
    }
    
    tcsetpgrp(STDIN_FILENO, getpgrp());
    
    if(resume_timeout_triggered) {
        printf("resume: job timed out\n");
        removeJob(jobNumber);
    } else {
        if(job) {
            int allExited = 1;
            for(int i = 0; i < job->numProcs; i++) {
                if(job->procs[i].state != 2) allExited = 0;
            }
            if(allExited) {
                removeJob(jobNumber);
            }
        }
    }
}
