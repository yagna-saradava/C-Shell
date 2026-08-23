#ifndef HOP_H
#define HOP_H

#include "lexer.h"
void processHop(token* tokens, int len);

typedef struct {
    char path[1024];
    int freq;
    long long last_visit;
} FrecencyEntry;

#endif
