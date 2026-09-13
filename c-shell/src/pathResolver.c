#include "../include/pathResolver.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

char *resolveCommandPath(char *cName) {
    if(strchr(cName, '/')) {
        if(access(cName, X_OK) == 0) return strdup(cName);
        return NULL;
    } else if(cName[0] == '%') {
        char cleanName[4096];
        int l = strlen(cName);
        for(int j=0; j < l-1; j++) cleanName[j] = cName[j+1];
        cleanName[l-1] = '\0';

        char *envPath = getenv("PATH");
        if(envPath) {
            char *cpy = strdup(envPath);
            char *dir = strtok(cpy, ":");
            while(dir) {
                char path[8192];
                snprintf(path, sizeof(path), "%s/%s", dir, cleanName);
                if(access(path, X_OK) == 0) {
                    free(cpy);
                    return strdup(path);
                }
                dir = strtok(NULL, ":");
            }
            free(cpy);
        }
        return NULL;
    } else {
        char cwd[4096];
        getcwd(cwd, sizeof(cwd));

        char absPath[8192];
        snprintf(absPath, sizeof(absPath), "%s/%s", cwd, cName);
        if(access(absPath, X_OK) == 0) return strdup(absPath);

        char *envPath = getenv("PATH");
        if(envPath) {
            char *cpy = strdup(envPath);
            char *dir = strtok(cpy, ":");
            while(dir) {
                snprintf(absPath, sizeof(absPath), "%s/%s", dir, cName);
                if(access(absPath, X_OK) == 0) {
                    free(cpy);
                    return strdup(absPath);
                }
                dir = strtok(NULL, ":");
            }
            free(cpy);
        }
        return NULL;
    }
}
