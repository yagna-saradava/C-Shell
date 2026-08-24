#include <string.h>
#include <unistd.h>
#include <stdlib.h>
#include <stdio.h>
#include <sys/wait.h>
#include "../include/cmdExecute.h"

static void executeCommand(const char* cmd, char* const* argv) {
    int pid = fork();
    if(pid < 0) {
        fprintf(stderr, "Fork Failed\n");
        exit(1);
    } else if(pid == 0) execvp(cmd,argv);
    else waitpid(pid, NULL, 0);
}

void processCommand(token* tokens, int len) {
    char** argv = malloc(sizeof(char*)*len);
    for(int i=0; i<len-1; i++) {
        int l = strlen(tokens[i].val)+1;
        argv[i] = malloc(l*sizeof(char));
        strcpy(argv[i], tokens[i].val);
    }
    argv[len-1] = NULL;

    char* cmd = tokens[0].val;
    if(strchr(cmd, '/')) {
        if(access(cmd, X_OK) == 0) executeCommand(cmd,argv);
        else exit(1);
    } else if(cmd[0] == '%') {
        int l = strlen(cmd);
        char executable[l-1];
        for(int i=0; i<l-1; i++) executable[i] = cmd[i+1];
        
        char* envPath = getenv("PATH");
        if(envPath) {
            char* cpy = strdup(envPath);
            char* dir = strtok(cpy, ":");
            while(dir) {
                char path[4096];
                snprintf(path, sizeof(path), "%s/%s", dir, executable);
                if(access(path, X_OK) == 0) {
                    executeCommand(executable,argv);
                    break;
                }

                dir = strtok(NULL, ":");
            }
            free(cpy);
        }
    } else {
        char cwd[2048];
        getcwd(cwd, sizeof(cwd));

        int done = 0;

        char absPath[4096];
        snprintf(absPath, sizeof(absPath), "%s/%s", cwd, cmd);
        if(access(absPath, X_OK) == 0) {
            executeCommand(cmd,argv);
            done = 1;
        }

        if(!done) {
            char* envPath = getenv("PATH");
            if(envPath) {
                char* cpy = strdup(envPath);
                char* dir = strtok(cpy, ":");
                while(dir) {
                    snprintf(absPath, sizeof(absPath), "%s/%s", dir, cmd);
                    if(access(absPath, X_OK) == 0) {
                        executeCommand(cmd,argv);
                        done = 1;
                        break;
                    }

                    dir = strtok(NULL, ":");
                }
                free(cpy);
            }
        }

        if(!done) printf("cshell: command not found (%s)\n", cmd);
    }

    for(int i=0; i<len-1; i++) free(argv[i]);
    free(argv);
}