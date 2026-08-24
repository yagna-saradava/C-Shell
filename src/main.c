#include <stdio.h>
#include <unistd.h>
#include <string.h>
#include <stdlib.h>
#include "../include/prompt_input.h"
#include "../include/lexer.h"
#include "../include/parser.h"
#include "../include/hop.h"
#include "../include/reveal.h"
#include "../include/peek.h"
#include "../include/locate.h"
#include "../include/cmdExecute.h"

cshellState shell;

int main() {
    getcwd(shell.home, sizeof(shell.home));
    shell.hasPre = 0;
    char buffer[1025];
    
    while(1) {
        char* prompt = getPrompt();
        printf("%s ", prompt);

        if(fgets(buffer, 1025, stdin) == NULL) {
            clearerr(stdin);
            printf("\n");
            continue;
        }

        buffer[strcspn(buffer, "\n")] = '\0';
        int returnSize = 0;
        token* tkns = lexerTokens(buffer, &returnSize);
        int state = parseInput(tkns, returnSize);
        if(state == 0) {
            printf("cshell: invalid syntax\n");
            continue;
        } else if(curState != NORMAL) {
            printf("cshell: invalid syntax\n");
            curState = NORMAL;
            continue;
        }

        if(tkns[0].val != NULL && !strcmp(tkns[0].val, "hop")) processHop(tkns, returnSize);
        else if(tkns[0].val != NULL && !strcmp(tkns[0].val, "reveal")) {
            int all = 0, recursive = 0;
            int idx = 1;
            while(tkns[idx].val != NULL && tkns[idx].val[0] == '-') {
                char* string = tkns[idx].val;
                for(int i=0; i<strlen(string); i++) {
                    if(string[i] == 'a') all = 1;
                    if(string[i] == 't') recursive = 1;
                }
                idx++;
            }
            char* dir = tkns[idx].val;

            if(dir == NULL) dir = ".";
            printLs(dir, all, recursive);
        } else if(tkns[0].val != NULL && !strcmp(tkns[0].val, "peek")) {
            int cnt = 0, rev = 0;
            int idx = 1;
            while(tkns[idx].val != NULL && tkns[idx].val[0] == '-') {
                char* string = tkns[idx].val;
                for(int i=0; i<strlen(string); i++) {
                    if(string[i] == 'n') cnt = 1;
                    if(string[i] == 'r') rev = 1;
                }
                idx++;
            }
            processPeek(tkns, returnSize, cnt, rev);
        } else if(tkns[0].val != NULL && !strcmp(tkns[0].val, "locate")) {
            if(returnSize == 1 || tkns[1].val == NULL) printf("locate: invalid syntax\n");
            else processLocate(tkns, returnSize);
        } else processCommand(tkns, returnSize);
    }
    return 0;
}
