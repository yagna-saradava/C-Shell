#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <stdbool.h>
#include "../include/prompt_input.h"

static char* processDir(char* input, const char* home) {
    size_t l = strlen(home);
    bool homePresent = true;

    if(strlen(input)<l) homePresent = false;
    else {
        for(size_t i=0; i<l; i++) {
            if(home[i] != input[i]) {
                homePresent = false;
                break;
            }
        }
    }

    if(homePresent) {
        char* answer = malloc(strlen(input)+l);
        answer[0] = '~';
        int idx = 1;
        for(size_t i=l; i<strlen(input); i++) answer[idx++] = input[i];
        answer[idx] = '\0';
        return answer;
    } else return input;
}

char* getPrompt() {
    // username
    char* user = getenv("USER");

    // hostname
    char hostname[512];
    gethostname(hostname, sizeof(hostname));
    
    // path before parsing
    char tmp[1024];
    getcwd(tmp, sizeof(tmp));

    // actual path after doing all modifications
    char* dir = processDir(tmp, shell.home);

    char* prompt = malloc(sizeof(char)*2056);
    snprintf(prompt, 2056, "<%s@%s:%s>", user, hostname, dir);

    return prompt;
}
