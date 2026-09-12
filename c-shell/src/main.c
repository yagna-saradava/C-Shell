#include <stdio.h>
#include <unistd.h>
#include <string.h>
#include <stdlib.h>
#include "../include/prompt_input.h"
#include "../include/lexer.h"
#include "../include/parser.h"
// #include "../include/hop.h"
// #include "../include/reveal.h"
// #include "../include/peek.h"
// #include "../include/locate.h"
#include "../include/cmdExecute.h"
#include "../include/backgroundExec.h"

cshellState shell;

int main() {
    initSigchld();
    getcwd(shell.home, sizeof(shell.home));
    shell.hasPre = 0;
    char buffer[1025];
    
    while(1) {
        checkJobs();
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

        execSequential(tkns, returnSize);
    }
    return 0;
}
