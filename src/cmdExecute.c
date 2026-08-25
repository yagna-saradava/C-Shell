#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/wait.h>
#include "../include/cmdExecute.h"

static void executeCommand(
    const char* cmd, 
    char* const* argv, 
    char** inputFiles, 
    int inputLen, 
    char** outputFiles, 
    int* outputModes, 
    int outputLen
) {
    // =================
    // input redirection
    // =================
    int tmpFd = -1;
    if(inputLen > 0) {
        // create temp file to write inputs from all files
        char tmpName[] = "/tmp/input_XXXXXX";
        tmpFd = mkstemp(tmpName);
        if(tmpFd<0) {
            fprintf(stderr, "cshell: could not create temporary file\n");
            return;
        }
        unlink(tmpName);

        // read one by one form all files and store in tmpFd
        char buffer[4096];
        for(int i=0; i<inputLen; i++) {
            int fd = open(inputFiles[i], O_RDONLY);
            if(fd<0) {
                fprintf(stderr, "cshell: no such file or directory\n");
                close(tmpFd);
                return;
            }

            int bytesRd = 0;
            while((bytesRd = read(fd, buffer, sizeof(buffer))) > 0) {
                int bytesWr = write(tmpFd, buffer, bytesRd);
                if(bytesWr < 0) {
                    close(fd);
                    close(tmpFd);
                    return;
                }
            }

            close(fd);

            if(bytesRd < 0) {
                close(tmpFd);
                return;
            }
        }

        // move to start to start reading
        if(lseek(tmpFd, 0, SEEK_SET) < 0) {
            close(tmpFd);
            return;
        }
    }

    // ==============================================
    // output redirection - redirect into a temp file
    // ==============================================
    int outputFd = -1;
    int fd[outputLen];
    if(outputLen > 0) {
        // open all output files and store their fds in an array
        for(int i=0; i<outputLen; i++) {
            if(outputModes[i] == 0) { // >
                fd[i] = open(
                    outputFiles[i], 
                    O_WRONLY | O_CREAT | O_TRUNC, 
                    0644
                );
            } else {    // >>
                fd[i] = open(
                    outputFiles[i],
                    O_WRONLY | O_CREAT | O_APPEND,
                    0644
                );
            }
        }

        char tmpName[] = "/tmp/output_XXXXXX";
        outputFd = mkstemp(tmpName);
        if(outputFd < 0) {
            fprintf(stderr, "cshell: unable to create file for writing output\n");
            if(tmpFd >= 0) close(tmpFd);
            return;
        }
        unlink(tmpName);
    }

    // ====
    // Fork
    // ====
    int pid = fork();
    if(pid < 0) {
        fprintf(stderr, "Fork Failed\n");
        if(tmpFd >= 0) close(tmpFd);
        if(outputFd >= 0) close(outputFd);
        exit(1);
    } else if(pid == 0) {   // child
        if(inputLen > 0) {
            if(dup2(tmpFd, STDIN_FILENO) < 0) {
                close(tmpFd);
                exit(1);
            }
            close(tmpFd);
        }
        if(outputLen > 0) {
            if(dup2(outputFd, STDOUT_FILENO) < 0) {
                close(outputFd);
                exit(1);
            }
            close(outputFd);
        }
        execvp(cmd, argv);

        // execvp returns only if it fails
        fprintf(stderr, "cshell: execution failed\n");
        exit(1);
    } else {
        if(tmpFd >= 0) close(tmpFd);
        waitpid(pid, NULL, 0);
    }

    // ======================================
    // from temp, write into all output files
    // ======================================
    if(outputLen > 0) {
        lseek(outputFd, 0, SEEK_SET);
        char buffer[4096];

        int bytesRd = 0;
        while((bytesRd = read(outputFd, buffer, sizeof(buffer))) > 0) {
            for(int i=0; i<outputLen; i++) {
                int bytesWr = write(fd[i], buffer, bytesRd);
                if(bytesWr < 0) {
                    close(fd[i]);
                    close(outputFd);
                    return;
                }
            }
        }

        // close all file descriptors
        close(outputFd);
        for(int i=0; i<outputLen; i++) close(fd[i]);
    }
}

void processCommand(token* tokens, int len) {
    char** argv = malloc(sizeof(char*)*len);
    int argc = 1;
    char** input_files = malloc(sizeof(char*)*len);
    int inputLen = 0;
    char** output_files = malloc(sizeof(char*)*len);
    int* output_modes = malloc(sizeof(int)*len);
    int outputLen = 0;

    argv[0] = malloc(sizeof(char)*(strlen(tokens[0].val)+1));
    strcpy(argv[0], tokens[0].val);

    int i=1;
    while(i<len-1) {
        if(tokens[i].type == OP_LT) {
            int l = strlen(tokens[++i].val)+1;
            input_files[inputLen] = malloc(l*sizeof(char));
            strcpy(input_files[inputLen], tokens[i].val);
            inputLen++; i++;
        } else if(tokens[i].type == OP_GT || tokens[i].type == OP_GTGT) {
            int l = strlen(tokens[++i].val)+1;
            output_files[outputLen] = malloc(l*sizeof(char));
            strcpy(output_files[outputLen], tokens[i].val);
            output_modes[outputLen] = (tokens[i-1].type == OP_GT) ? 0 : 1;
            outputLen++; i++;
        } else {
            int l = strlen(tokens[i].val)+1;
            argv[argc] = malloc(sizeof(char)*l);
            strcpy(argv[argc], tokens[i].val);
            i++; argc++;
        }
    }
    argv[argc] = NULL;

    char* cmd = tokens[0].val;
    if(strchr(cmd, '/')) {
        if(access(cmd, X_OK) == 0) executeCommand(cmd, argv, input_files, inputLen, output_files, output_modes, outputLen);
        else exit(1);
    } else if(cmd[0] == '%') {
        int l = strlen(cmd);
        char executable[l];
        for(int i=0; i<l-1; i++) executable[i] = cmd[i+1];
        
        char* envPath = getenv("PATH");
        if(envPath) {
            char* cpy = strdup(envPath);
            char* dir = strtok(cpy, ":");
            while(dir) {
                char path[4096];
                snprintf(path, sizeof(path), "%s/%s", dir, executable);
                if(access(path, X_OK) == 0) {
                    executeCommand(executable, argv, input_files, inputLen, output_files, output_modes, outputLen);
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
            executeCommand(cmd, argv, input_files, inputLen, output_files, output_modes, outputLen);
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
                        executeCommand(cmd, argv, input_files, inputLen, output_files, output_modes, outputLen);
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
    for(int i=0; i<inputLen; i++) free(input_files[i]);
    free(input_files);
    for(int i=0; i<outputLen; i++) free(output_files[i]);
    free(output_files);
    free(output_modes);
}