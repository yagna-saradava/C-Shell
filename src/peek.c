#include "../include/peek.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define CHUNK_SIZE 2048

static int lineIsEmpty(const char* line) {
    if(!line) return 1;
    for(int i=0; line[i]!='\0'; i++) {
        if(line[i]!='\n' && line[i]!='\r') return 0;
    }
    return 1;
}

static void prependCarry(char** carry, int* carryLen, int* carryCap, const char* piece, int pieceLen) {
    if(pieceLen <= 0) return;

    if(*carry == NULL || *carryLen + pieceLen >= *carryCap) {
        if(*carryCap == 0) *carryCap = 256;
        while(*carryLen + pieceLen >= *carryCap) *carryCap *= 2;
        *carry = realloc(*carry, *carryCap);
    }
    
    memmove(*carry + pieceLen, *carry, *carryLen);
    memcpy(*carry, piece, pieceLen);
    *carryLen += pieceLen;
    (*carry)[*carryLen] = '\0';
}

static void printRevLine(const char* line, int cnt, int* numbering) {
    if(cnt==1 && !lineIsEmpty(line)) printf("%d %s\n", (*numbering)--, line);
    else printf("%s\n", line);
}

static void peekFileForward(FILE* fp, int cnt, int* cntSt) {
    int counter = *cntSt;
    char* line = NULL;
    size_t cap = 0;

    while(getline(&line, &cap, fp) != -1) {
        if(cnt==1 && !lineIsEmpty(line)) printf("%d %s", counter++, line);
        else printf("%s", line);
    }
    free(line);
    *cntSt = counter;
}

static void peekFileRevSeekable(FILE* fp, int cnt, int* cntSt) {
    int fd = fileno(fp);

    // count non empty lines
    int nonEmptyCnt = 0;
    char* line = NULL;
    size_t cap = 0;
    while(getline(&line, &cap, fp) != -1) {
        if(!lineIsEmpty(line)) nonEmptyCnt++;
    }
    free(line);

    *cntSt += nonEmptyCnt;
    int numbering = *cntSt - 1;

    off_t curPos = lseek(fd, 0, SEEK_END); // go to end
    char leftover[CHUNK_SIZE];
    char* carry = malloc(256*sizeof(char));
    int carryLen = 0, carryCap = 256;
    carry[0] = '\0';
    int isEOF = 1;

    while(curPos > 0) {
        int toRead = (curPos >= CHUNK_SIZE) ? CHUNK_SIZE : curPos;
        curPos -= toRead;
        lseek(fd, curPos, SEEK_SET);    // go to end-toRead

        int bytesRead = read(fd, leftover, toRead); // read toRead bytes
        if(bytesRead <= 0) break;

        int idx = bytesRead - 1;

        // remove trailing \n and \r
        if(isEOF) {
            while(idx>=0 && (leftover[idx]=='\n' || leftover[idx]=='\r')) idx--;
            isEOF = 0;
        }

        // travel from back till we get \n
        while(idx >= 0) {
            int st = idx;
            while(st >= 0 && leftover[st] != '\n') st--;

            if(st >= 0) {   // means whole line is there in chunk
                int pieceLen = idx-st;
                prependCarry(&carry, &carryLen, &carryCap, leftover+st+1, pieceLen);
                printRevLine(carry, cnt, &numbering);

                carryLen = 0;
                carry[0] = '\0';

                idx = st-1;
                while(idx>=0 && leftover[idx]=='\r') idx--;
            } else {    // means there is no full line left in leftover a part of line is there so just add to carry
                prependCarry(&carry, &carryLen, &carryCap, leftover, idx+1);
                idx = -1;
            }
        }
    }

    printRevLine(carry, cnt, &numbering);
    free(carry);
}

static void peekFileRevNonSeekable(FILE* fp, int cnt, int* cntSt) {
    int linesCap = 64;
    char** lines = malloc(linesCap*sizeof(char*));
    int linesCount = 0;

    int nonEmptyCnt = 0;

    char* line = NULL;
    size_t cap = 0;

    while(getline(&line, &cap, fp) != -1) {
        if(linesCount >= linesCap) {
            linesCap *= 2;
            lines = realloc(lines, linesCap*sizeof(char*));
        }

        lines[linesCount] = strdup(line);
        linesCount++;
        if(!lineIsEmpty(line)) nonEmptyCnt++;
    }
    free(line);

    *cntSt += nonEmptyCnt;
    int numbering = *cntSt - 1;

    for(int i=linesCount-1; i>=0; i--) {
        if(cnt==1 && !lineIsEmpty(lines[i])) printf("%d %s", numbering--, lines[i]);
        else printf("%s", lines[i]);
        free(lines[i]);
    }
    free(lines);
}

static void peek_file(FILE* fp, int cnt, int rev, int* cntSt) {
    if(!fp) return;

    if(rev==0) peekFileForward(fp, cnt, cntSt);
    else {
        int fd = fileno(fp);
        int isSeekable = (fd!=-1 && lseek(fd,0,SEEK_CUR)==-1) ? 0 : 1;

        if(isSeekable) {
            fflush(fp);
            peekFileRevSeekable(fp, cnt, cntSt);
        } else peekFileRevNonSeekable(fp, cnt, cntSt);
    }

    if(fp == stdin) clearerr(stdin);
    else fclose(fp);
}

void processPeek(int argc, char** argv) {
    int cnt = 0, rev = 0;
    for(int i=1; i<argc; i++) {
        if(argv[i] != NULL && argv[i][0] == '-' && strcmp(argv[i], "-") != 0) {
            for(size_t j=0; j<strlen(argv[i]); j++) {
                if(argv[i][j] == 'n') cnt = 1;
                if(argv[i][j] == 'r') rev = 1;
            }
        }
    }

    int fileCount = 0;
    int cntSt = 1;
    for(int i=1; i<argc; i++) {
        if(argv[i] == NULL) break;
        if(argv[i][0]=='-' && strcmp(argv[i], "-")!=0) continue;
        
        fileCount++;
        FILE* fp;
        char* filePath = argv[i];
        if(strcmp(filePath, "-") != 0) {
            struct stat st;
            int status = stat(filePath, &st);
            if(status == 0 && S_ISDIR(st.st_mode)) {
                printf("peek: is a directory\n");
                continue;
            } else if(status < 0) {
                printf("peek: no such file or directory\n");
                continue;
            } else fp = fopen(filePath, "r");
        } else fp = stdin;
        peek_file(fp, cnt, rev, &cntSt);
    }

    if(fileCount == 0) peek_file(stdin, cnt, rev, &cntSt);
}
