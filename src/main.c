#include <stdio.h>
#include <unistd.h>
#include <stdlib.h>
#include "../include/prompt_input.h"

char home_dir[1024];

int main() {
    getcwd(home_dir, sizeof(home_dir));
    char buffer[1025];
    
    while(1) {
        char* prompt = getPrompt();
        printf("%s ", prompt);

        if(fgets(buffer, 1025, stdin) == NULL) {
            printf("\n");
            break;
        }
    }
    return 0;
}