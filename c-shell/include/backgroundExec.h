#ifndef BACKGROUNDEXEC_H
#define BACKGROUNDEXEC_H

#include <sys/types.h>
#include <unistd.h>

typedef struct {
    pid_t pid;
    char *cmdName;
    int state; // 0 = Running, 1 = Stopped, 2 = Exited
    int status;
} Process;

typedef struct {
    pid_t pgid;
    int jobNumber;
    int numProcs;
    int isDone;
    int status;
    Process procs[64];
    char *fullCmdName;
} Job;

extern Job jobs[1024];
extern int numJobs;

void addJob(pid_t pgid, int numProcs, pid_t *pids, char **cmdNames);
void addStoppedJob(pid_t pgid, int numProcs, pid_t *pids, char **cmdNames);
int hasStoppedJobs();
int hasBgJobs();
void killAllJobs();
void initSigchld();
void checkJobs();
void processActivities();
Job* getJobByNumber(int jobNumber);
void removeJob(int jobNumber);

#endif