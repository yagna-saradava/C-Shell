#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include "../include/lexer.h"
#include "../include/parser.h"
#include "../include/prompt_input.h"
#include "../include/backgroundExec.h"
#include "../include/cmdExecute.h"

cshellState shell;

void sigintHandler(int sig) {}

int main() {
    struct sigaction sa_int;
    sigemptyset(&sa_int.sa_mask);
    sa_int.sa_handler = sigintHandler;
    sa_int.sa_flags = 0; // Don't restart fgets, let it return NULL
    sigaction(SIGINT, &sa_int, NULL);

    signal(SIGTSTP, SIG_IGN);
    signal(SIGTTOU, SIG_IGN);

    initSigchld();
    getcwd(shell.home, sizeof(shell.home));
    shell.hasPre = 0;
    char buffer[1025];

    int ctrlD_count = 0;

    while(1) {
        checkJobs();
        char *prompt = getPrompt();
        printf("%s ", prompt);

        if(fgets(buffer, 1025, stdin) == NULL) {
            if(feof(stdin)) {
                if(hasStoppedJobs() && ctrlD_count == 0) {
                    printf("\ncshell: there are stopped jobs\n");
                    clearerr(stdin);
                    ctrlD_count = 1;
                    continue;
                }
                killAllJobs();
                printf("\n");
                break;
            }
            clearerr(stdin);
            printf("\n");
            continue;
        }
    
        ctrlD_count = 0;

        buffer[strcspn(buffer, "\n")] = '\0';
        int returnSize = 0;
        token *tkns = lexerTokens(buffer, &returnSize);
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
