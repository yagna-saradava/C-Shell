#include <string.h>
#include <stdlib.h>
#include "../include/lexer.h"

static token tokens[1024];
static int tokensIdx = 0;
static char buffer[1024];
static int bufferIdx = -1;

state curState = NORMAL;

static void readBuffer() {
    tokens[tokensIdx].val = malloc(bufferIdx+2);
    tokens[tokensIdx].type = TOK_WORD;

    tokens[tokensIdx].val[bufferIdx+1] = '\0';
    while(bufferIdx>=0) {
        tokens[tokensIdx].val[bufferIdx] = buffer[bufferIdx];
        bufferIdx--;
    }
    tokensIdx++;
}

token* lexerTokens(const char* string, int* returnSize) {
    int pos = 0;
    int l = strlen(string);
    while(pos <= l) {
        if(string[pos] == ' ' || string[pos] == '\t' || string[pos] == '\r' || string[pos] == '\n') {
            if(bufferIdx>=0) readBuffer();
            pos++;
        } else if(string[pos] == '\0') {
            if(bufferIdx>=0) readBuffer();

            tokens[tokensIdx].type = TOK_END;
            tokens[tokensIdx].val = NULL;
            tokensIdx++;
            pos++;
        } else if(string[pos] == '|') {
            if(bufferIdx>=0) readBuffer();

            tokens[tokensIdx].type = OP_PIPE;
            tokens[tokensIdx].val = NULL;
            tokensIdx++;
            pos++;
        } else if(string[pos] == '&') {
            if(bufferIdx>=0) readBuffer();

            tokens[tokensIdx].type = OP_AMP;
            tokens[tokensIdx].val = NULL;
            tokensIdx++;
            pos++;
        } else if(string[pos] == ';') {
            if(bufferIdx>=0) readBuffer();

            tokens[tokensIdx].type = OP_SEMI;
            tokens[tokensIdx].val = NULL;
            tokensIdx++;
            pos++;
        } else if(string[pos] == '<') {
            if(bufferIdx>=0) readBuffer();

            tokens[tokensIdx].type = OP_LT;
            tokens[tokensIdx].val = NULL;
            tokensIdx++;
            pos++;
        } else if(string[pos] == '>' && pos+1 < l && string[pos+1] == '>') {
            if(bufferIdx>=0) readBuffer();

            tokens[tokensIdx].type = OP_GTGT;
            tokens[tokensIdx].val = NULL;
            tokensIdx++;
            pos+=2;
        } else if(string[pos] == '>') {
            if(bufferIdx>=0) readBuffer();

            tokens[tokensIdx].type = OP_GT;
            tokens[tokensIdx].val = NULL;
            tokensIdx++;
            pos++;
        } else if(string[pos] == '\\') {
            curState = ESCAPE;
            pos++;
            if(pos<l) {
                buffer[++bufferIdx] = string[pos];
                curState = NORMAL;
                pos++;
            } else break;
        }
        else if(string[pos] == '\'') {
            curState = SINGLE;
            pos++;
            while(pos < l) {
                if(string[pos] == '\'') {
                    curState = NORMAL;
                    break;
                }
                buffer[++bufferIdx] = string[pos++];
            }
            pos++;
        } else if(string[pos] == '"') {
            curState = DOUBLE;
            pos++;
            while(pos < l) {
                if(string[pos] == '\\') {
                    curState = ESCAPE;
                    pos++;
                    if(pos<l && string[pos] != '"') {
                        buffer[++bufferIdx] = string[pos];
                        curState = DOUBLE;
                        pos++;
                        // printf("ASCII=%d\n", string[pos]);
                    } else break;
                } else if(string[pos] == '\'') {
                    curState = SINGLE;
                    pos++;
                    while(pos < l) {
                        if(string[pos] == '\'') {
                            curState = DOUBLE;
                            break;
                        }
                        buffer[++bufferIdx] = string[pos++];
                    }
                    pos++;
                } else if(string[pos] == '"') {
                    curState = NORMAL;
                    break;
                } else buffer[++bufferIdx] = string[pos++];
            }
            pos++;
        } else buffer[++bufferIdx] = string[pos++];
    }

    if(bufferIdx>=0) readBuffer();

    *returnSize = tokensIdx;
    tokensIdx = 0;
    return tokens;
}
