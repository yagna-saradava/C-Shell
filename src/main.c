#include <stdio.h>
#include <unistd.h>
#include <string.h>
#include <stdlib.h>
#include "../include/prompt_input.h"
#include "../include/lexer.h"
#include "../include/parser.h"
#include "../include/hop.h"

cshellState shell;

int main() {
    getcwd(shell.home, sizeof(shell.home));
    shell.hasPre = 0;
    char buffer[1025];
    
    while(1) {
        char* prompt = getPrompt();
        printf("%s ", prompt);

        if(fgets(buffer, 1025, stdin) == NULL) {
            printf("\n");
            break;
        }

        buffer[strcspn(buffer, "\n")] = '\0';
        int returnSize = 0;
        token* tkns = lexerTokens(buffer, &returnSize);
        // printf("%d\n", returnSize);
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
    }
    return 0;
}