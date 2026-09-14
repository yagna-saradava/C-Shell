#include "../include/backgroundExec.h"
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>

Job jobs[1024];
int numJobs = 0;

int getNextJobNum() {
    int num = 1;
    while (1) {
        int found = 0;
        for (int i = 0; i < numJobs; i++) {
            if (jobs[i].jobNumber == num) {
                found = 1;
                break;
            }
        }
        if (!found) return num;
        num++;
    }
}

void addJob(pid_t pgid, int numProcs, pid_t *pids, char **cmdNames) {
    jobs[numJobs].pgid = pgid;
    jobs[numJobs].jobNumber = getNextJobNum();
    jobs[numJobs].numProcs = numProcs;
    jobs[numJobs].isDone = 0;
    jobs[numJobs].status = 0;
    
    char buffer[4096] = "";
    for(int i = 0; i < numProcs; i++) {
        strcat(buffer, cmdNames[i]);
        if(i < numProcs - 1) strcat(buffer, " | ");
    }
    jobs[numJobs].fullCmdName = strdup(buffer);

    for (int i = 0; i < numProcs; i++) {
        jobs[numJobs].procs[i].pid = pids[i];
        jobs[numJobs].procs[i].cmdName = strdup(cmdNames[i]);
        jobs[numJobs].procs[i].state = 0; // Running
        jobs[numJobs].procs[i].status = 0;
    }
    printf("[%d] %d\n", jobs[numJobs].jobNumber, pgid);
    numJobs++;
}

void addStoppedJob(pid_t pgid, int numProcs, pid_t* pids, char** cmdNames) {
    jobs[numJobs].pgid = pgid;
    jobs[numJobs].jobNumber = getNextJobNum();
    jobs[numJobs].numProcs = numProcs;
    jobs[numJobs].isDone = 0;
    jobs[numJobs].status = 0;

    char buffer[4096] = "";
    for(int i = 0; i < numProcs; i++) {
        strcat(buffer, cmdNames[i]);
        if(i < numProcs - 1) strcat(buffer, " | ");
    }
    jobs[numJobs].fullCmdName = strdup(buffer);

    for(int i=0; i<numProcs; i++) {
        jobs[numJobs].procs[i].pid = pids[i];
        jobs[numJobs].procs[i].cmdName = strdup(cmdNames[i]);
        jobs[numJobs].procs[i].state = 1; // Stopped
        jobs[numJobs].procs[i].status = 0;
    }
    printf("\n[%d] + Stopped    %s\n", jobs[numJobs].jobNumber, jobs[numJobs].fullCmdName);
    numJobs++;
}

int hasStoppedJobs() {
    for(int i=0; i<numJobs; i++) {
        if(jobs[i].isDone) continue;
        for(int j=0; j<jobs[i].numProcs; j++) {
            if(jobs[i].procs[j].state == 1) return 1;
        }
    }
    return 0;
}

int hasBgJobs() {
    for(int i=0; i<numJobs; i++) {
        if(!jobs[i].isDone) return 1;
    }
    return 0;
}

void killAllJobs() {
    for(int i=0; i<numJobs; i++) {
        if(!jobs[i].isDone) kill(-jobs[i].pgid, SIGHUP);
    }
}

static void sigchldHandler(int sig) {
    int status;
    for(int i=0; i<numJobs; i++) {
        if(jobs[i].isDone) continue;

        for(int j=0; j<jobs[i].numProcs; j++) {
            if(jobs[i].procs[j].state != 2) {
                pid_t pid;
                while((pid = waitpid(jobs[i].procs[j].pid, &status, WNOHANG | WUNTRACED | WCONTINUED)) > 0) {
                    if(WIFEXITED(status) || WIFSIGNALED(status)) {
                        jobs[i].procs[j].state = 2; // Exited
                        jobs[i].procs[j].status = status;
                        if(WIFEXITED(status)) printf("\n%s with pid %d exited normally\n", jobs[i].procs[j].cmdName, jobs[i].procs[j].pid);
                        else printf("\n%s with pid %d exited abnormally\n", jobs[i].procs[j].cmdName, jobs[i].procs[j].pid);
                        fflush(stdout);
                    } else if(WIFSTOPPED(status)) {
                        jobs[i].procs[j].state = 1; // Stopped
                    } else if(WIFCONTINUED(status)) {
                        jobs[i].procs[j].state = 0; // Running
                    }
                }
            }
        }
    
        int allDone = 1;
        for(int j=0; j<jobs[i].numProcs; j++) {
            if(jobs[i].procs[j].state != 2) {
                allDone = 0;
                break;
            }
        }
        if(allDone) jobs[i].isDone = 1;
    }
}

void initSigchld() {
    struct sigaction sa;
    sigemptyset(&sa.sa_mask);
    sa.sa_handler = sigchldHandler;
    sa.sa_flags = SA_RESTART;
    sigaction(SIGCHLD, &sa, NULL);
}

void checkJobs() {
    sigset_t mask;
    sigemptyset(&mask);
    sigaddset(&mask, SIGCHLD);
    sigprocmask(SIG_BLOCK, &mask, NULL);

    for(int i=0; i<numJobs; i++) {
        if(jobs[i].isDone) {
            for(int j=0; j<jobs[i].numProcs; j++) {
                free(jobs[i].procs[j].cmdName);
            }

            for(int j=i; j<numJobs-1; j++) jobs[j] = jobs[j + 1];
            numJobs--;
            i--;
        }
    }

    sigprocmask(SIG_UNBLOCK, &mask, NULL);
}

void processActivities() {
    sigset_t mask;
    sigemptyset(&mask);
    sigaddset(&mask, SIGCHLD);
    sigprocmask(SIG_BLOCK, &mask, NULL);

    for(int i=0; i<numJobs; i++) {
        if(jobs[i].isDone) continue;

        int activeCount = 0;
        for(int j=0; j<jobs[i].numProcs; j++) {
            if(jobs[i].procs[j].state != 2) activeCount++;
        }
        if(activeCount == 0) continue;

        printf("[%d] pgid %d\n", jobs[i].jobNumber, jobs[i].pgid);
        for(int j=0; j<jobs[i].numProcs; j++) {
            if(jobs[i].procs[j].state == 2) continue;
            const char *stateStr = (jobs[i].procs[j].state == 1) ? "Stopped" : "Running";
            printf("  %d %s %s\n", jobs[i].procs[j].pid, jobs[i].procs[j].cmdName, stateStr);
        }
    }

    sigprocmask(SIG_UNBLOCK, &mask, NULL);
}

Job* getJobByNumber(int jobNumber) {
    for (int i = 0; i < numJobs; i++) {
        if (jobs[i].jobNumber == jobNumber) return &jobs[i];
    }
    return NULL;
}

void removeJob(int jobNumber) {
    sigset_t mask;
    sigemptyset(&mask);
    sigaddset(&mask, SIGCHLD);
    sigprocmask(SIG_BLOCK, &mask, NULL);
    for (int i = 0; i < numJobs; i++) {
        if (jobs[i].jobNumber == jobNumber) {
            for (int j = 0; j < jobs[i].numProcs; j++) {
                free(jobs[i].procs[j].cmdName);
            }
            free(jobs[i].fullCmdName);
            for (int j = i; j < numJobs - 1; j++) {
                jobs[j] = jobs[j + 1];
            }
            numJobs--;
            break;
        }
    }
    sigprocmask(SIG_UNBLOCK, &mask, NULL);
}
