#ifndef PROMPT_INPUT_H
#define PROMPT_INPUT_H

typedef struct {
    char home[1024];
    char preDir[1024];
    int hasPre;
} cshellState;

extern cshellState shell;

char* getPrompt();

#endif
