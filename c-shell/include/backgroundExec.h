#ifndef BACKGROUNDEXEC_H
#define BACKGROUNDEXEC_H

#include <unistd.h>
#include <sys/types.h>

typedef struct {
    pid_t pid;
    int jobNumber;
    char* cmdName;
    int isDone;
    int status;
} Job;

extern Job jobs[1024];
extern int numJobs;
extern int nextJobNum;

void addJob(pid_t pid, char* cmdName);
// void sigchldHandler(int sig);
void initSigchld();
void checkJobs();

#endif