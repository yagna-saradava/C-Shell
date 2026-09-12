#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/wait.h>
#include <signal.h>
#include "../include/cmdExecute.h"
#include "../include/hop.h"
#include "../include/peek.h"
#include "../include/locate.h"
#include "../include/reveal.h"
#include "../include/backgroundExec.h"

// for input redirection
static int setupInput(command* cmd) {
    int tmpFd = -1;
    if(cmd->inputLen > 0) {
        // create temp file to write inputs from all files
        char tmpName[] = "/tmp/input_XXXXXX";
        tmpFd = mkstemp(tmpName);
        if(tmpFd<0) {
            fprintf(stderr, "cshell: could not create temporary file\n");
            return -1;
        }
        unlink(tmpName);

        // read one by one form all files and store in tmpFd
        char buffer[4096];
        for(int i=0; i<cmd->inputLen; i++) {
            int fd = open(cmd->input_files[i], O_RDONLY);
            if(fd<0) {
                fprintf(stderr, "cshell: no such file or directory\n");
                close(tmpFd);
                return -1;
            }

            int readBytes = 0;
            while((readBytes = read(fd, buffer, sizeof(buffer))) > 0) write(tmpFd, buffer, readBytes);
            close(fd);
        }

        lseek(tmpFd, 0, SEEK_SET);   // move to start to start reading
    }
    return tmpFd;
}

// for output redirection
static outputDescriptor* setupOutput(command* cmd) {
    outputDescriptor* result = malloc(sizeof(outputDescriptor));

    result->outputFd = -1;
    result->fd = malloc(sizeof(int)*cmd->outputLen);
    if(cmd->outputLen > 0) {
        // open all output files and store their fds in an array
        for(int i=0; i<cmd->outputLen; i++) {
            if(cmd->output_modes[i] == 0) result->fd[i] = open(cmd->output_files[i], O_WRONLY | O_CREAT | O_TRUNC, 0644);
            else result->fd[i] = open(cmd->output_files[i], O_WRONLY | O_CREAT | O_APPEND, 0644);
        }

        char tmpName[] = "/tmp/output_XXXXXX";
        result->outputFd = mkstemp(tmpName);
        if(result->outputFd < 0) {
            fprintf(stderr, "cshell: unable to create file for writing output\n");
            return NULL;
        }
        unlink(tmpName);
    }

    return result;
}

// handle 4 cmds created in Part B separately
static int isBuiltinCommand(command* cmd) {
    if(
        cmd->argc > 0 && 
        cmd->argv[0] != NULL && (
            !strcmp(cmd->argv[0], "hop") || 
            !strcmp(cmd->argv[0], "reveal") || 
            !strcmp(cmd->argv[0], "peek") || 
            !strcmp(cmd->argv[0], "locate")
        )
    ) return 1;
    else return 0;
}

static void runBuiltinCommand(command* cmd) {
    if(!strcmp(cmd->argv[0], "hop")) processHop(cmd->argc, cmd->argv);
    else if(!strcmp(cmd->argv[0], "reveal")) processReveal(cmd->argc, cmd->argv);
    else if(!strcmp(cmd->argv[0], "peek")) processPeek(cmd->argc, cmd->argv);
    else if(!strcmp(cmd->argv[0], "locate")) processLocate(cmd->argc, cmd->argv);
}

// execute a single command
static void executeCommand(command* cmd, int isBg, char* origName) {
    int bgPid = -1;
    if(isBg) {
        sigset_t mask;
        sigemptyset(&mask);
        sigaddset(&mask, SIGCHLD);
        sigprocmask(SIG_BLOCK, &mask, NULL);

        bgPid = fork();
        if(bgPid < 0) {
            fprintf(stderr, "Fork Failed\n"); 
            sigprocmask(SIG_UNBLOCK, &mask, NULL);
            exit(1); 
        } else if(bgPid > 0) {  //parent
            addJob(bgPid, origName); 
            sigprocmask(SIG_UNBLOCK, &mask, NULL);
            return; 
        } else {
            sigprocmask(SIG_UNBLOCK, &mask, NULL);
            setpgid(0, 0);   // child
        }
    }
    int tmpFd = setupInput(cmd);
    outputDescriptor* od = setupOutput(cmd);

    int pid = fork();
    if(pid < 0) {
        fprintf(stderr, "Fork Failed\n");
        if(tmpFd >= 0) close(tmpFd);
        if(od->outputFd >= 0) close(od->outputFd);
        exit(1);
    } else if(pid == 0) {   // child
        if(cmd->inputLen > 0) {
            if(dup2(tmpFd, STDIN_FILENO) < 0) {
                close(tmpFd);
                exit(1);
            }
            close(tmpFd);
        }
        if(cmd->outputLen > 0) {
            if(dup2(od->outputFd, STDOUT_FILENO) < 0) {
                close(od->outputFd);
                exit(1);
            }
            close(od->outputFd);
        }
        if (isBuiltinCommand(cmd)) {
            runBuiltinCommand(cmd);
            exit(0);
        }
        execvp(cmd->argv[0], cmd->argv);
        fprintf(stderr, "cshell: command not found (%s)\n", cmd->argv[0]);
        exit(1);
    } else {
        if(tmpFd >= 0) close(tmpFd);
        waitpid(pid, NULL, 0);
    }

    // from temp, write into all output files
    if(cmd->outputLen > 0) {
        lseek(od->outputFd, 0, SEEK_SET);
        char buffer[4096];

        int readBytes = 0;
        while((readBytes = read(od->outputFd, buffer, sizeof(buffer))) > 0) {
            for(int i=0; i<cmd->outputLen; i++) write(od->fd[i], buffer, readBytes);
        }

        // close all file descriptors
        close(od->outputFd);
        for(int i=0; i<cmd->outputLen; i++) close(od->fd[i]);
    }

    free(od);
    if(isBg) exit(0);
}

// handle pipelines and execute accordingly
static int execPipe(token* tokens, int len, int isBg) {
    int pipeCnt = 0;
    for(int i=0; i<len; i++) {
        if(tokens[i].type == OP_PIPE) pipeCnt++;
    }
    int cmdCnt = pipeCnt + 1;

    command** cmd = malloc(cmdCnt*sizeof(command*));
    for(int i=0; i<cmdCnt; i++) {
        cmd[i] = malloc(sizeof(command));
        cmd[i]->argv = malloc(sizeof(char*)*len);
        cmd[i]->argc = 0;
        cmd[i]->input_files = malloc(sizeof(char*)*len);
        cmd[i]->inputLen = 0;
        cmd[i]->output_files = malloc(sizeof(char*)*len);
        cmd[i]->output_modes = malloc(sizeof(int)*len);
        cmd[i]->outputLen = 0;
    }

    int cmdIdx=0, tknSt=0;
    for(int i=0; i<=len; i++) {
        if(i==len || tokens[i].type == OP_PIPE) {
            command* cur = cmd[cmdIdx];

            int j = tknSt;
            while(j < i) {
                if(tokens[j].type == TOK_END) { j++; continue; }
                if(tokens[j].type == OP_LT) {
                    j++;
                    if(j<i && tokens[j].type == TOK_WORD) {
                        int l = strlen(tokens[j].val)+1;
                        cur->input_files[cur->inputLen] = malloc(l*sizeof(char));
                        strcpy(cur->input_files[cur->inputLen], tokens[j].val);
                        cur->inputLen++; j++;
                    }
                } else if(tokens[j].type == OP_GT || tokens[j].type == OP_GTGT) {
                    tokentype prevType = tokens[j].type;
                    j++;
                    if(j<i && tokens[j].type == TOK_WORD) {
                        int l = strlen(tokens[j].val)+1;
                        cur->output_files[cur->outputLen] = malloc(l*sizeof(char));
                        strcpy(cur->output_files[cur->outputLen], tokens[j].val);
                        cur->output_modes[cur->outputLen] = (prevType == OP_GT) ? 0 : 1;
                        cur->outputLen++; j++;
                    }
                } else if(tokens[j].type == TOK_WORD) {
                    int l = strlen(tokens[j].val)+1;
                    cur->argv[cur->argc] = malloc(sizeof(char)*l);
                    strcpy(cur->argv[cur->argc], tokens[j].val);
                    j++; cur->argc++;
                } else j++;
            }
            cur->argv[cur->argc] = NULL;
            cmdIdx++;
            tknSt = i+1;
        }
    }

    int retVal = 0;
    int bgPid = -1;
    if(isBg) {
        sigset_t mask;
        sigemptyset(&mask);
        sigaddset(&mask, SIGCHLD);
        sigprocmask(SIG_BLOCK, &mask, NULL);

        bgPid = fork();
        if(bgPid < 0) {
            fprintf(stderr, "Fork Failed\n"); 
            sigprocmask(SIG_UNBLOCK, &mask, NULL);
            return 1; 
        } else if(bgPid > 0) {  // parent
            addJob(bgPid, cmd[0]->argv[0]);
            sigprocmask(SIG_UNBLOCK, &mask, NULL);
            for(int i=0; i<cmdCnt; i++) {
                for(int j=0; j<cmd[i]->argc; j++) free(cmd[i]->argv[j]);
                for(int j=0; j<cmd[i]->inputLen; j++) free(cmd[i]->input_files[j]);
                for(int j=0; j<cmd[i]->outputLen; j++) free(cmd[i]->output_files[j]);
                free(cmd[i]->argv);
                free(cmd[i]->input_files);
                free(cmd[i]->output_files);
                free(cmd[i]->output_modes);
                free(cmd[i]);
            }
            free(cmd);
            return 0;
        } else {
            sigprocmask(SIG_UNBLOCK, &mask, NULL);
            setpgid(0, 0);   //child
        }
    }

    int pipes[pipeCnt][2];
    for(int i=0; i<pipeCnt; i++) {
        if(pipe(pipes[i]) < 0) {
            fprintf(stderr, "Pipe Failed\n");
            for(int j=0; j<i; j++) {
                close(pipes[j][0]);
                close(pipes[j][1]);
            }
            return 1;   //fail
        }
    }

    pid_t pids[cmdCnt];
    for(int i=0; i<cmdCnt; i++) {
        pids[i] = fork();
        if(pids[i] < 0) {
            fprintf(stderr, "Fork Failed\n");
            for(int j=0; j<pipeCnt; j++) {
                close(pipes[j][0]);
                close(pipes[j][1]);
            }
            for(int j=0; j<i; j++) waitpid(pids[j], NULL, 0);
            return 1;   //fail
        } else if(pids[i] == 0) {   // child
            if(i>0) {
                if(dup2(pipes[i-1][0], STDIN_FILENO) < 0) {
                    exit(1);
                    retVal = 1; //fail
                }
            }
            if(i<cmdCnt-1) {
                if(dup2(pipes[i][1], STDOUT_FILENO) < 0) {
                    exit(1);
                    retVal = 1; //fail
                }
            }
            for(int j=0; j<pipeCnt; j++) {
                close(pipes[j][0]);
                close(pipes[j][1]);
            }
            executeCommand(cmd[i], 0, cmd[i]->argv[0]);
            exit(0);
            retVal = 0; //success
        }
    }

    for(int j=0; j<pipeCnt; j++) {
        close(pipes[j][0]);
        close(pipes[j][1]);
    }
    for(int i=0; i<cmdCnt; i++) waitpid(pids[i], NULL, 0);

    for(int i=0; i<cmdCnt; i++) {
        for(int j=0; j<cmd[i]->argc; j++) free(cmd[i]->argv[j]);
        for(int j=0; j<cmd[i]->inputLen; j++) free(cmd[i]->input_files[j]);
        for(int j=0; j<cmd[i]->outputLen; j++) free(cmd[i]->output_files[j]);
        free(cmd[i]->argv);
        free(cmd[i]->input_files);
        free(cmd[i]->output_files);
        free(cmd[i]->output_modes);
        free(cmd[i]);
    }
    free(cmd);

    return retVal;
}

// find if there are pipes and if not then run directly else handle control to pipe controller
static int processCommand(token* tokens, int len, int isBg) {
    int pipeCnt = 0;
    for(int i=0; i<len; i++) {
        if(tokens[i].type == OP_PIPE) pipeCnt++;
    }

    if(pipeCnt > 0) {
        return execPipe(tokens, len, isBg);
    }

    command* cmd = malloc(sizeof(command));
    cmd->argv = malloc(sizeof(char*)*len);
    cmd->argc = 0;
    cmd->input_files = malloc(sizeof(char*)*len);
    cmd->inputLen = 0;
    cmd->output_files = malloc(sizeof(char*)*len);
    cmd->output_modes = malloc(sizeof(int)*len);
    cmd->outputLen = 0;

    int j=0;
    int retVal = 0;
    while(j<len) {
        if(tokens[j].type == TOK_END) { j++; continue; }
        if(tokens[j].type == OP_LT) {
            j++;
            if(j < len && tokens[j].type == TOK_WORD) {
                int l = strlen(tokens[j].val)+1;
                cmd->input_files[cmd->inputLen] = malloc(l*sizeof(char));
                strcpy(cmd->input_files[cmd->inputLen], tokens[j].val);
                cmd->inputLen++; j++;
            }
        } else if(tokens[j].type == OP_GT || tokens[j].type == OP_GTGT) {
            tokentype prevType = tokens[j].type;
            j++;
            if(j < len && tokens[j].type == TOK_WORD) {
                int l = strlen(tokens[j].val)+1;
                cmd->output_files[cmd->outputLen] = malloc(l*sizeof(char));
                strcpy(cmd->output_files[cmd->outputLen], tokens[j].val);
                cmd->output_modes[cmd->outputLen] = (prevType == OP_GT) ? 0 : 1;
                cmd->outputLen++; j++;
            }
        } else if(tokens[j].type == TOK_WORD) {
            int l = strlen(tokens[j].val)+1;
            cmd->argv[cmd->argc] = malloc(sizeof(char)*l);
            strcpy(cmd->argv[cmd->argc], tokens[j].val);
            j++; cmd->argc++;
        } else j++;
    }
    cmd->argv[cmd->argc] = NULL;

    if(cmd->argc == 0 || cmd->argv[0] == NULL) {
        for(int j=0; j<cmd->argc; j++) free(cmd->argv[j]);
        for(int j=0; j<cmd->inputLen; j++) free(cmd->input_files[j]);
        for(int j=0; j<cmd->outputLen; j++) free(cmd->output_files[j]);
        free(cmd->argv);
        free(cmd->input_files);
        free(cmd->output_files);
        free(cmd->output_modes);
        free(cmd);
        return 1;   //fail
    }

    if(isBuiltinCommand(cmd)) {
        int bgPid = -1;
        char* origName = cmd->argv[0];
        if(isBg) {
            sigset_t mask;
            sigemptyset(&mask);
            sigaddset(&mask, SIGCHLD);
            sigprocmask(SIG_BLOCK, &mask, NULL);

            bgPid = fork();
            if(bgPid < 0) { 
                fprintf(stderr, "Fork Failed\n"); 
                sigprocmask(SIG_UNBLOCK, &mask, NULL);
                return 1; 
            } else if(bgPid > 0) { // parent
                addJob(bgPid, origName);
                sigprocmask(SIG_UNBLOCK, &mask, NULL);
                for(int j=0; j<cmd->argc; j++) free(cmd->argv[j]);
                for(int j=0; j<cmd->inputLen; j++) free(cmd->input_files[j]);
                for(int j=0; j<cmd->outputLen; j++) free(cmd->output_files[j]);
                free(cmd->argv); 
                free(cmd->input_files); 
                free(cmd->output_files); 
                free(cmd->output_modes); 
                free(cmd);
                return 0;
            } else {
                sigprocmask(SIG_UNBLOCK, &mask, NULL);
                setpgid(0, 0);
            }
        }

        int saved_stdout = dup(STDOUT_FILENO);
        int saved_stdin = dup(STDIN_FILENO);
        
        int tmpFd = setupInput(cmd);
        outputDescriptor* od = setupOutput(cmd);
        
        if(cmd->inputLen > 0) {
            dup2(tmpFd, STDIN_FILENO);
            close(tmpFd);
        }
        if(cmd->outputLen > 0) {
            dup2(od->outputFd, STDOUT_FILENO);
        }
        
        runBuiltinCommand(cmd);
        fflush(stdout);
        
        dup2(saved_stdout, STDOUT_FILENO);
        dup2(saved_stdin, STDIN_FILENO);
        close(saved_stdout);
        close(saved_stdin);
        
        if(cmd->outputLen > 0) {
            lseek(od->outputFd, 0, SEEK_SET);
            char buffer[4096];
            int readBytes = 0;
            while((readBytes = read(od->outputFd, buffer, sizeof(buffer))) > 0) {
                for(int i=0; i<cmd->outputLen; i++) write(od->fd[i], buffer, readBytes);
            }
            close(od->outputFd);
            for(int i=0; i<cmd->outputLen; i++) close(od->fd[i]);
        }
        free(od);
        
        for(int j=0; j<cmd->argc; j++) free(cmd->argv[j]);
        for(int j=0; j<cmd->inputLen; j++) free(cmd->input_files[j]);
        for(int j=0; j<cmd->outputLen; j++) free(cmd->output_files[j]);
        free(cmd->argv);
        free(cmd->input_files);
        free(cmd->output_files);
        free(cmd->output_modes);
        free(cmd);
        if(isBg) exit(0);
        return 0; //success
    }

    char* cName = cmd->argv[0];
    char* origName = strdup(cName);
    if(strchr(cName, '/')) {
        if(access(cName, X_OK) == 0) executeCommand(cmd, isBg, origName);
        else retVal = 1; //fail
    } else if(cName[0] == '%') {
        int l = strlen(cName);
        for(int j=0; j<l-1; j++) cmd->argv[0][j] = cName[j+1];
        cmd->argv[0][l-1] = '\0';
        
        int done = 0;
        char* envPath = getenv("PATH");
        if(envPath) {
            char* cpy = strdup(envPath);
            char* dir = strtok(cpy, ":");
            while(dir) {
                char path[4096];
                snprintf(path, sizeof(path), "%s/%s", dir, cmd->argv[0]);
                if(access(path, X_OK) == 0) {
                    free(cmd->argv[0]);
                    cmd->argv[0] = strdup(path);
                    executeCommand(cmd, isBg, origName);
                    done = 1;
                    break;
                }

                dir = strtok(NULL, ":");
            }
            free(cpy);
        }
        if(!done) {
            printf("cshell: command not found (%s)\n", cmd->argv[0]);
            retVal = 1; //fail
        } else retVal = 0;  //success
    } else {
        char cwd[2048];
        getcwd(cwd, sizeof(cwd));

        int done = 0;

        char absPath[4096];
        snprintf(absPath, sizeof(absPath), "%s/%s", cwd, cName);
        if(access(absPath, X_OK) == 0) {
            free(cmd->argv[0]);
            cmd->argv[0] = strdup(absPath);
            executeCommand(cmd, isBg, origName);
            done = 1;
        }

        if(!done) {
            char* envPath = getenv("PATH");
            if(envPath) {
                char* cpy = strdup(envPath);
                char* dir = strtok(cpy, ":");
                while(dir) {
                    snprintf(absPath, sizeof(absPath), "%s/%s", dir, cName);
                    if(access(absPath, X_OK) == 0) {
                        free(cmd->argv[0]);
                        cmd->argv[0] = strdup(absPath);
                        executeCommand(cmd, isBg, origName);
                        done = 1;
                        break;
                    }

                    dir = strtok(NULL, ":");
                }
                free(cpy);
            }
        }

        if(!done) {
            printf("cshell: command not found (%s)\n", cName);
            retVal = 1; //fail
        } else retVal = 0;  // success
    }
    free(origName);
    for(int j=0; j<cmd->argc; j++) free(cmd->argv[j]);
    free(cmd->argv);
    for(int j=0; j<cmd->inputLen; j++) free(cmd->input_files[j]);
    free(cmd->input_files);
    for(int j=0; j<cmd->outputLen; j++) free(cmd->output_files[j]);
    free(cmd->output_files);
    free(cmd->output_modes);
    free(cmd);

    return retVal;
}

void execSequential(token* tokens, int len) {
    token** oneCmd = malloc(sizeof(token*)*len);
    int* bgFlags = malloc(sizeof(int)*len);
    int cmdCount = -1;

    for(int i=0; i<len; i++) {
        if(tokens[i].type != OP_SEMI && tokens[i].type != OP_AMP) {
            cmdCount++;
            oneCmd[cmdCount] = malloc(sizeof(token)*len);
            int idx = 0;
            while(i<len && tokens[i].type != OP_SEMI && tokens[i].type != OP_AMP) oneCmd[cmdCount][idx++] = tokens[i++];
            bgFlags[cmdCount] = (i<len && tokens[i].type == OP_AMP) ? 1 : 0;
            if(processCommand(oneCmd[cmdCount], idx, bgFlags[cmdCount])) break;
        }
    }

    for(int i=0; i<=cmdCount; i++) free(oneCmd[i]);
    free(oneCmd);
    free(bgFlags);
}