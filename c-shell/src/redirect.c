#include "../include/redirect.h"
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

// for input redirection
int setupInput(command *cmd) {
    int tmpFd = -1;
    if (cmd->inputLen > 0) {
        // create temp file to write inputs from all files
        char tmpName[] = "/tmp/input_XXXXXX";
        tmpFd = mkstemp(tmpName);
        if (tmpFd < 0) {
            fprintf(stderr, "cshell: could not create temporary file\n");
            return -1;
        }
        unlink(tmpName);

        // read one by one form all files and store in tmpFd
        char buffer[4096];
        for (int i = 0; i < cmd->inputLen; i++) {
            int fd = open(cmd->input_files[i], O_RDONLY);
            if (fd < 0) {
                fprintf(stderr, "cshell: no such file or directory\n");
                close(tmpFd);
                return -1;
            }

            int readBytes = 0;
            while ((readBytes = read(fd, buffer, sizeof(buffer))) > 0)
                write(tmpFd, buffer, readBytes);
            close(fd);
        }

        lseek(tmpFd, 0, SEEK_SET); // move to start to start reading
    }
    return tmpFd;
}

// for output redirection
outputDescriptor *setupOutput(command *cmd) {
    outputDescriptor *result = malloc(sizeof(outputDescriptor));

    result->outputFd = -1;
    result->fd = malloc(sizeof(int) * cmd->outputLen);
    if (cmd->outputLen > 0) {
        // open all output files and store their fds in an array
        for (int i = 0; i < cmd->outputLen; i++) {
            if (cmd->output_modes[i] == 0)
                result->fd[i] =
                        open(cmd->output_files[i], O_WRONLY | O_CREAT | O_TRUNC, 0644);
            else
                result->fd[i] =
                        open(cmd->output_files[i], O_WRONLY | O_CREAT | O_APPEND, 0644);
        }

        char tmpName[] = "/tmp/output_XXXXXX";
        result->outputFd = mkstemp(tmpName);
        if (result->outputFd < 0) {
            fprintf(stderr, "cshell: unable to create file for writing output\n");
            return NULL;
        }
        unlink(tmpName);
    }

    return result;
}
