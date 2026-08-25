#include "../include/reveal.h"
#include "../include/prompt_input.h"
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

typedef struct dirent dirent;

static int cmp(const void* a, const void* b) {
    const dirent* stra = *(const dirent**)a;
    const dirent* strb = *(const dirent**)b;
    return strcmp(stra->d_name, strb->d_name);
}

static void printLsHelper(const char* path, const char* prefix, int showAll, int recursive) {
    DIR* dir = opendir(path);
    if(dir == NULL) return;

    int cap=16, cnt=0;
    dirent** files = malloc(sizeof(dirent*)*cap);
    dirent* temp;
    while((temp = readdir(dir)) != NULL) {
        if(cnt >= cap) {
            cap *= 2;
            files = realloc(files, cap*sizeof(dirent*));
        }
        files[cnt] = malloc(sizeof(dirent));
        *files[cnt++] = *temp;
    }
    closedir(dir);
    qsort(files, cnt, sizeof(dirent*), cmp);

    for(int i=0; i<cnt; i++) {
        if(showAll == 0 && files[i]->d_name[0] == '.') {
            free(files[i]);
            continue;
        } else if(recursive && (strcmp(files[i]->d_name,".")==0 || strcmp(files[i]->d_name,"..")==0)) {
            free(files[i]);
            continue;
        }

        char full_path[1024];
        snprintf(full_path, sizeof(full_path), "%s/%s", path, files[i]->d_name);
        struct stat st;
        int isDir = (stat(full_path, &st) == 0 && S_ISDIR(st.st_mode));

        char nxtPrefix[2048];
        if(strlen(prefix) == 0) snprintf(nxtPrefix, sizeof(nxtPrefix), "%s", files[i]->d_name);
        else snprintf(nxtPrefix, sizeof(nxtPrefix), "%s/%s", prefix, files[i]->d_name);
        
        if(isDir && recursive) {
            printf("%s/\n", nxtPrefix);
            if(strcmp(files[i]->d_name, ".")!=0 && strcmp(files[i]->d_name,"..")!=0) {
                char nxtPath[2048];
                snprintf(nxtPath, sizeof(nxtPath), "%s/%s", path, files[i]->d_name);
                printLsHelper(nxtPath, nxtPrefix, showAll, recursive);
            }
        } else printf("%s\n", nxtPrefix);

        free(files[i]);
    }
    free(files);
}

void printLs(const char* path, int showAll, int recursive) {
    char target_path[2048];
    
    if(strcmp(path, "~")==0) {
        snprintf(target_path, sizeof(target_path), "%s", shell.home);
    } else if(strcmp(path, "-")==0) {
        if(!shell.hasPre) {
            printf("reveal: no such directory\n");
            return;
        }
        snprintf(target_path, sizeof(target_path), "%s", shell.preDir);
    } else {
        snprintf(target_path, sizeof(target_path), "%s", path);
    }

    struct stat st;
    if (stat(target_path, &st) != 0 || !S_ISDIR(st.st_mode)) {
        printf("reveal: no such directory\n");
        return;
    }
    printLsHelper(target_path, "", showAll, recursive);
}

void processReveal(int argc, char** argv) {
    int all = 0, recursive = 0;
    int idx = 1;
    while(idx < argc && argv[idx] != NULL && argv[idx][0] == '-') {
        char* string = argv[idx];
        for(size_t i=0; i<strlen(string); i++) {
            if(string[i] == 'a') all = 1;
            if(string[i] == 't') recursive = 1;
        }
        idx++;
    }
    char* dir = (idx < argc) ? argv[idx] : NULL;
    if(dir == NULL) dir = ".";
    printLs(dir, all, recursive);
}
