#include "../include/backgroundExec.h"
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>

Job jobs[1024];
int numJobs = 0;
int nextJobNum = 1;

void addJob(pid_t pid, char* cmdName) {
    jobs[numJobs].pid = pid;
    jobs[numJobs].jobNumber = nextJobNum++;
    jobs[numJobs].cmdName = strdup(cmdName);
    jobs[numJobs].isDone = 0;
    jobs[numJobs].status = 0;
    printf("[%d] %d\n", jobs[numJobs].jobNumber, pid);
    numJobs++;
}

static void sigchldHandler(int sig) {
  	int status;
  	pid_t pid;
  	while ((pid = waitpid(-1, &status, WNOHANG)) > 0) {
    // means that child is done. Find it in jobs list and mark done with exit
    	for (int i = 0; i < numJobs; i++) {
      		if (jobs[i].pid == pid && !jobs[i].isDone) {
        		jobs[i].isDone = 1;
        		jobs[i].status = status;
        		break;
      		}
    	}
  	}
}

void initSigchld() {
  	struct sigaction sa;
  	sigemptyset(&sa.sa_mask);
  	sa.sa_handler = sigchldHandler;
  	sa.sa_flags = SA_RESTART | SA_NOCLDSTOP;
  	sigaction(SIGCHLD, &sa, NULL);
}

void checkJobs() {
  	sigset_t mask;
  	sigemptyset(&mask);
  	sigaddset(&mask, SIGCHLD);
  	sigprocmask(SIG_BLOCK, &mask, NULL);

  	for (int i = 0; i < numJobs; i++) {
  	  	if (jobs[i].isDone) {
  	  	  	if (WIFEXITED(jobs[i].status))
  	  	  	  	printf("%s with pid %d exited normally\n", jobs[i].cmdName, jobs[i].pid);
  	  	  	else if (WIFSIGNALED(jobs[i].status))
  	  	  	  	printf("%s with pid %d exited abnormally\n", jobs[i].cmdName, jobs[i].pid);

  	  	  	free(jobs[i].cmdName);
  	  	  	for (int j = i; j < numJobs - 1; j++) jobs[j] = jobs[j + 1];
	  	  	numJobs--;
	  	  	i--;
  	  	}
  	}
  
  	sigprocmask(SIG_UNBLOCK, &mask, NULL);
}
