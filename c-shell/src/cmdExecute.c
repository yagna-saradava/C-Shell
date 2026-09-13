#include "../include/cmdExecute.h"
#include "../include/backgroundExec.h"
#include "../include/builtin.h"
#include "../include/cmdParse.h"
#include "../include/pathResolver.h"
#include "../include/redirect.h"
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <termios.h>
#include <unistd.h>

char* getFullCommandStr(command *cmd) {
    char buffer[4096] = "";
    for (int i = 0; i < cmd->argc; i++) {
        strcat(buffer, cmd->argv[i]);
        if (i < cmd->argc - 1) strcat(buffer, " ");
    }
    return strdup(buffer);
}

// execute a single command
static void executeCommand(command *cmd, int isBg, char *origName) {
    int tmpFd = setupInput(cmd);
    outputDescriptor *od = setupOutput(cmd);

    sigset_t mask;
    if(isBg) {
        sigemptyset(&mask);
        sigaddset(&mask, SIGCHLD);
        sigprocmask(SIG_BLOCK, &mask, NULL);
    }

    int pid = fork();
    if(pid < 0) {
        fprintf(stderr, "Fork Failed\n");
        if(tmpFd >= 0) close(tmpFd);
        if(od && od->outputFd >= 0) close(od->outputFd);
        if(isBg) sigprocmask(SIG_UNBLOCK, &mask, NULL);
        return;
    } else if(pid == 0) { // child
        setpgid(0, 0);
        if(!isBg) tcsetpgrp(STDIN_FILENO, getpid());

        signal(SIGINT, SIG_DFL);
        signal(SIGTSTP, SIG_DFL);
        signal(SIGTTOU, SIG_DFL);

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
        if(isBuiltinCommand(cmd)) {
            runBuiltinCommand(cmd);
            exit(0);
        }
        execvp(cmd->argv[0], cmd->argv);
        fprintf(stderr, "cshell: command not found (%s)\n", cmd->argv[0]);
        exit(1);
    } else {
        setpgid(pid, pid);
        if(isBg) {
            addJob(pid, 1, &pid, &origName);
            sigprocmask(SIG_UNBLOCK, &mask, NULL);
        } else {
            tcsetpgrp(STDIN_FILENO, pid);
            int status;
            waitpid(pid, &status, WUNTRACED);
            tcsetpgrp(STDIN_FILENO, getpgrp());

            if(WIFSTOPPED(status)) addStoppedJob(pid, 1, &pid, &origName);

            // from temp, write into all output files
            if(cmd->outputLen > 0 && od) {
                lseek(od->outputFd, 0, SEEK_SET);
                char buffer[4096];

                int readBytes = 0;
                while ((readBytes = read(od->outputFd, buffer, sizeof(buffer))) > 0) {
                    for (int i = 0; i < cmd->outputLen; i++)
                        write(od->fd[i], buffer, readBytes);
                }
            }
        }

        // close all file descriptors
        if(cmd->outputLen > 0 && od) {
            close(od->outputFd);
            for(int i=0; i<cmd->outputLen; i++)
                close(od->fd[i]);
        }

        if(tmpFd >= 0) close(tmpFd);
        if(od) free(od);
    }
}

// handle pipelines and execute accordingly
static int execPipe(token *tokens, int len, int isBg) {
    int pipeCnt = 0;
    for(int i=0; i<len; i++) {
        if(tokens[i].type == OP_PIPE)
            pipeCnt++;
    }
    int cmdCnt = pipeCnt + 1;

    command **cmd = malloc(cmdCnt * sizeof(command *));
    int cmdIdx = 0, tknSt = 0;
    for(int i=0; i<=len; i++) {
        if(i == len || tokens[i].type == OP_PIPE) {
            cmd[cmdIdx++] = parseCommandTokens(tokens + tknSt, i - tknSt);
            tknSt = i + 1;
        }
    }

    int retVal = 0;

    int pipes[pipeCnt][2];
    for (int i = 0; i < pipeCnt; i++) {
        if (pipe(pipes[i]) < 0) {
            fprintf(stderr, "Pipe Failed\n");
            for (int j = 0; j < i; j++) {
                close(pipes[j][0]);
                close(pipes[j][1]);
            }
            return 1; // fail
        }
    }

    sigset_t mask;
    if (isBg) {
        sigemptyset(&mask);
        sigaddset(&mask, SIGCHLD);
        sigprocmask(SIG_BLOCK, &mask, NULL);
    }

    outputDescriptor **ods = malloc(cmdCnt * sizeof(outputDescriptor *));
    int *tmpFds = malloc(cmdCnt * sizeof(int));
    for(int i=0; i<cmdCnt; i++) {
        tmpFds[i] = setupInput(cmd[i]);
        ods[i] = setupOutput(cmd[i]);
    }

    pid_t pids[cmdCnt];
    for (int i = 0; i < cmdCnt; i++) {
        pids[i] = fork();
        if (pids[i] < 0) {
            fprintf(stderr, "Fork Failed\n");
            for (int j = 0; j < pipeCnt; j++) {
                close(pipes[j][0]);
                close(pipes[j][1]);
            }
            for(int j=0; j<cmdCnt; j++) {
                if (tmpFds[j] >= 0) close(tmpFds[j]);
                if (ods[j]) {
                    if(ods[j]->outputFd >= 0) close(ods[j]->outputFd);
                    for(int k=0; k<cmd[j]->outputLen; k++) close(ods[j]->fd[k]);
                    free(ods[j]);
                }
            }
            free(tmpFds);
            free(ods);
            for (int j = 0; j < i; j++)
                waitpid(pids[j], NULL, 0);
            if (isBg)
                sigprocmask(SIG_UNBLOCK, &mask, NULL);
            return 1;                // fail
        } else if (pids[i] == 0) { // child
            if (i == 0)
                setpgid(0, 0);
            else
                setpgid(0, pids[0]);

            if (!isBg) {
                pid_t pgid = (i == 0) ? getpid() : pids[0];
                tcsetpgrp(STDIN_FILENO, pgid);
            }

            signal(SIGINT, SIG_DFL);
            signal(SIGTSTP, SIG_DFL);
            signal(SIGTTOU, SIG_DFL);

            if (i > 0) {
                if (dup2(pipes[i - 1][0], STDIN_FILENO) < 0)
                    exit(1);
            }
            if (i < cmdCnt - 1) {
                if (dup2(pipes[i][1], STDOUT_FILENO) < 0)
                    exit(1);
            }
            for (int j = 0; j < pipeCnt; j++) {
                close(pipes[j][0]);
                close(pipes[j][1]);
            }
            
            if(cmd[i]->inputLen > 0) {
                if(dup2(tmpFds[i], STDIN_FILENO) < 0) {
                    close(tmpFds[i]);
                    exit(1);
                }
                close(tmpFds[i]);
            }
            if(cmd[i]->outputLen > 0) {
                if(dup2(ods[i]->outputFd, STDOUT_FILENO) < 0) {
                    close(ods[i]->outputFd);
                    exit(1);
                }
                close(ods[i]->outputFd);
            }

            if(isBuiltinCommand(cmd[i])) {
                runBuiltinCommand(cmd[i]);
                exit(0);
            }

            execvp(cmd[i]->argv[0], cmd[i]->argv);
            fprintf(stderr, "cshell: command not found (%s)\n", cmd[i]->argv[0]);
            exit(1);
        } else {
            if (i == 0)
                setpgid(pids[i], pids[i]);
            else
                setpgid(pids[i], pids[0]);
        }
    }

    for (int j = 0; j < pipeCnt; j++) {
        close(pipes[j][0]);
        close(pipes[j][1]);
    }

    if (isBg) {
        char **cmdNames = malloc(sizeof(char *) * cmdCnt);
        for (int i = 0; i < cmdCnt; i++)
            cmdNames[i] = getFullCommandStr(cmd[i]);
        addJob(pids[0], cmdCnt, pids, cmdNames);
        for (int i = 0; i < cmdCnt; i++) free(cmdNames[i]);
        free(cmdNames);
        sigprocmask(SIG_UNBLOCK, &mask, NULL);
    } else {
        tcsetpgrp(STDIN_FILENO, pids[0]);
        int status;
        int stopped = 0;
        for (int i = 0; i < cmdCnt; i++) {
            waitpid(pids[i], &status, WUNTRACED);
            if (WIFSTOPPED(status))
                stopped = 1;
        }
        tcsetpgrp(STDIN_FILENO, getpgrp());

        if (stopped) {
            char **cmdNames = malloc(sizeof(char *) * cmdCnt);
            for (int i = 0; i < cmdCnt; i++)
                cmdNames[i] = getFullCommandStr(cmd[i]);
            addStoppedJob(pids[0], cmdCnt, pids, cmdNames);
            for (int i = 0; i < cmdCnt; i++) free(cmdNames[i]);
            free(cmdNames);
        }
        }

    for(int i=0; i<cmdCnt; i++) {
        if(cmd[i]->outputLen > 0 && ods[i]) {
            lseek(ods[i]->outputFd, 0, SEEK_SET);
            char buffer[4096];
            int readBytes = 0;
            while ((readBytes = read(ods[i]->outputFd, buffer, sizeof(buffer))) > 0) {
                for (int j = 0; j < cmd[i]->outputLen; j++)
                    write(ods[i]->fd[j], buffer, readBytes);
            }
            close(ods[i]->outputFd);
            for(int j=0; j<cmd[i]->outputLen; j++)
                close(ods[i]->fd[j]);
            free(ods[i]);
        }
        if (tmpFds[i] >= 0) close(tmpFds[i]);
    }
    free(ods);
    free(tmpFds);

    for (int i = 0; i < cmdCnt; i++) {
        freeCommand(cmd[i]);
    }
    free(cmd);

    return retVal;
}

// find if there are pipes and if not then run directly else handle control to
// pipe controller
static int processCommand(token *tokens, int len, int isBg) {
    int pipeCnt = 0;
    for (int i = 0; i < len; i++) {
        if (tokens[i].type == OP_PIPE)
            pipeCnt++;
    }

    if (pipeCnt > 0) {
        return execPipe(tokens, len, isBg);
    }

    command *cmd = parseCommandTokens(tokens, len);
    int retVal = 0;

    if (cmd->argc == 0 || cmd->argv[0] == NULL) {
        freeCommand(cmd);
        return 1; // fail
    }

    if (isBuiltinCommand(cmd)) {
        int bgPid = -1;
        char *origName = getFullCommandStr(cmd);
        if (isBg) {
            sigset_t mask;
            sigemptyset(&mask);
            sigaddset(&mask, SIGCHLD);
            sigprocmask(SIG_BLOCK, &mask, NULL);

            bgPid = fork();
            if (bgPid < 0) {
                fprintf(stderr, "Fork Failed\n");
                sigprocmask(SIG_UNBLOCK, &mask, NULL);
                free(origName);
                freeCommand(cmd);
                return 1;
            } else if (bgPid > 0) { // parent
                setpgid(bgPid, bgPid);
                addJob(bgPid, 1, &bgPid, &origName);
                sigprocmask(SIG_UNBLOCK, &mask, NULL);
                free(origName);
                freeCommand(cmd);
                return 0;
            } else {
                sigprocmask(SIG_UNBLOCK, &mask, NULL);
                setpgid(0, 0);
            }
        }
        free(origName);

        int saved_stdout = dup(STDOUT_FILENO);
        int saved_stdin = dup(STDIN_FILENO);

        int tmpFd = setupInput(cmd);
        outputDescriptor *od = setupOutput(cmd);

        if (cmd->inputLen > 0) {
            dup2(tmpFd, STDIN_FILENO);
            close(tmpFd);
        }
        if (cmd->outputLen > 0 && od) {
            dup2(od->outputFd, STDOUT_FILENO);
        }

        runBuiltinCommand(cmd);
        fflush(stdout);

        dup2(saved_stdout, STDOUT_FILENO);
        dup2(saved_stdin, STDIN_FILENO);
        close(saved_stdout);
        close(saved_stdin);

        if (cmd->outputLen > 0 && od) {
            lseek(od->outputFd, 0, SEEK_SET);
            char buffer[4096];
            int readBytes = 0;
            while ((readBytes = read(od->outputFd, buffer, sizeof(buffer))) > 0) {
                for (int i = 0; i < cmd->outputLen; i++)
                    write(od->fd[i], buffer, readBytes);
            }
            close(od->outputFd);
            for (int i = 0; i < cmd->outputLen; i++)
                close(od->fd[i]);
        }
        if (od)
            free(od);

        freeCommand(cmd);
        if (isBg)
            exit(0);
        return 0; // success
    }

    char *cName = cmd->argv[0];
    char *origName = getFullCommandStr(cmd);
    char *resolvedPath = resolveCommandPath(cName);

    if (resolvedPath) {
        free(cmd->argv[0]);
        cmd->argv[0] = resolvedPath;
        executeCommand(cmd, isBg, origName);
        retVal = 0; // success
    } else {
        printf("cshell: command not found (%s)\n", cName);
        retVal = 1; // fail
    }

    free(origName);
    freeCommand(cmd);

    return retVal;
}

void execSequential(token *tokens, int len) {
    token **oneCmd = malloc(sizeof(token *) * len);
    int *bgFlags = malloc(sizeof(int) * len);
    int cmdCount = -1;

    for (int i = 0; i < len; i++) {
        if (tokens[i].type != OP_SEMI && tokens[i].type != OP_AMP) {
            cmdCount++;
            oneCmd[cmdCount] = malloc(sizeof(token) * len);
            int idx = 0;
            while (i < len && tokens[i].type != OP_SEMI && tokens[i].type != OP_AMP)
                oneCmd[cmdCount][idx++] = tokens[i++];
            bgFlags[cmdCount] = (i < len && tokens[i].type == OP_AMP) ? 1 : 0;
            if (processCommand(oneCmd[cmdCount], idx, bgFlags[cmdCount]))
                break;
        }
    }

    for (int i = 0; i <= cmdCount; i++)
        free(oneCmd[i]);
    free(oneCmd);
    free(bgFlags);
}