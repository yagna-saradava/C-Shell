#ifndef CMDEXECUTE_H
#define CMDEXECUTE_H

#include "lexer.h"
void execSequential(token* tokens, int len);

typedef struct {
    char** argv;
    int argc;

    char** input_files;
    int inputLen;

    char** output_files;
    int* output_modes;
    int outputLen;
} command;

typedef struct {
    int* fd;
    int outputFd;
} outputDescriptor;

#endif
