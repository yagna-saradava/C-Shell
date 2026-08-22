#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <stdbool.h>
#include "../include/prompt_input.h"

static char* processDir(char* input, const char* home) {
    int l = strlen(home);
    bool homePresent = true;

    for(int i=0; i<l; i++) {
        if(home[i] == input[i]) continue;
        else {
            homePresent = false;
            break;
        }
    }

    char* answer = malloc(sizeof(char)*strlen(input));
    if(homePresent) {
        answer[0] = '~';
        for(int i=l; i<strlen(input); i++) answer[i+1] = input[i];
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
    char* dir = processDir(tmp, home_dir);

    char* prompt = malloc(sizeof(char)*2056);
    snprintf(prompt, 2056, "<%s@%s:%s>", user, hostname, dir);

    return prompt;
}