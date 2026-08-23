#include "../include/locate.h"
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <stdio.h>

static void locateOne(const char* path) {
    if(path == NULL) return;
    int found = 0;
    char cwd[2048];
    getcwd(cwd, sizeof(cwd));

    // check in current directory
    char absPath[4096];
    snprintf(absPath, sizeof(absPath), "%s/%s", cwd, path);
    if(access(absPath, X_OK) == 0) {
        printf("%s\n", absPath);
        found = 1;
    }

    char* envPath = getenv("PATH");
    if(envPath) {
        char* cpy = strdup(envPath);
		char* dir = strtok(cpy, ":");
		while(dir) {
			snprintf(absPath, sizeof(absPath), "%s/%s", dir, path);
			if(access(absPath, X_OK) == 0) {
				printf("%s\n", absPath);
				found = 1;
			}
			
			dir = strtok(NULL, ":");
		}
		free(cpy);
    }

    if(found == 0) printf("locate: command not found (%s)\n", path);
}

void processLocate(token* tokens, int len) {
    for(int i=1; i<len; i++) {
        if(tokens[i].val == NULL) break;
        char* path = tokens[i].val;
        locateOne(path);
    }
}