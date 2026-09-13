#include "../include/ping.h"
#include "../include/backgroundExec.h"
#include <stdio.h>
#include <stdlib.h>
#include <signal.h>
#include <ctype.h>

void processPing(int argc, char** argv) {
    if(argc != 3) {
        printf("ping: invalid syntax\n");
        return;
    }
    
    // Validate signal_number is a valid non-negative integer
    char* sigStr = argv[2];
    for(int i = 0; sigStr[i] != '\0'; i++) {
        if(!isdigit(sigStr[i])) {
            printf("ping: invalid syntax\n");
            return;
        }
    }
    
    int origSig = atoi(sigStr);
    int sigToSend = origSig % 64;
    
    char* targetStr = argv[1];
    if(targetStr[0] == '%') {
        int jobNum = atoi(targetStr + 1);
        Job* job = getJobByNumber(jobNum);
        if(!job) {
            printf("ping: no such process found\n");
            return;
        }
        // Sent to the entire process group
        kill(-job->pgid, sigToSend);
    } else {
        // Target is a PID
        for(int i = 0; targetStr[i] != '\0'; i++) {
            if(!isdigit(targetStr[i])) {
                printf("ping: no such process found\n");
                return;
            }
        }
        int targetPid = atoi(targetStr);
        int found = 0;
        
        // ping may only target pids the shell itself spawned and is tracking
        for(int i = 0; i < numJobs; i++) {
            for(int j = 0; j < jobs[i].numProcs; j++) {
                if(jobs[i].procs[j].pid == targetPid) {
                    found = 1;
                    break;
                }
            }
            if(found) break;
        }
        
        if(!found) {
            printf("ping: no such process found\n");
            return;
        }
        
        kill(targetPid, sigToSend);
    }
    
    printf("Sent signal %d to %s\n", origSig, targetStr);
}
