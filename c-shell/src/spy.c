#include "../include/spy.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <dirent.h>

static const char* getFileType(const char* path) {
    struct stat st;

    if(stat(path, &st) == -1) return "UNKNOWN";
    if(S_ISREG(st.st_mode)) return "REG";
    if(S_ISDIR(st.st_mode)) return "DIR";
    if(S_ISCHR(st.st_mode)) return "CHR";
    if(S_ISFIFO(st.st_mode)) return "FIFO";
    if(S_ISLNK(st.st_mode)) return "LNK";
    if(S_ISSOCK(st.st_mode)) return "SOCK";
    if(S_ISBLK(st.st_mode)) return "BLK";
    return "UNKNOWN";
}

static void printSpyEntry(int pid, const char* fd, const char* path) {
    printf("%d\t%s\t%s\t%s\n", pid, fd, getFileType(path), path);
}

void processSpy(int argc, char** argv) {
    if(argc > 2) {
        printf("spy: invalid syntax\n");
        return;
    }

    int pid = getpid();
    if(argc == 2) {
        pid = atoi(argv[1]);
    }

    char procPath[256];
    snprintf(procPath, sizeof(procPath), "/proc/%d", pid);
    
    struct stat st;
    if(stat(procPath, &st) == -1 || !S_ISDIR(st.st_mode)) {
        printf("spy: no such process\n");
        return;
    }

    printf("PID\tFD\tTYPE\tPATH\n");

    char target[1024];
    char linkPath[1024];
    ssize_t len;

    // cwd
    snprintf(linkPath, sizeof(linkPath), "/proc/%d/cwd", pid);
    if((len = readlink(linkPath, target, sizeof(target)-1)) != -1) {
        target[len] = '\0';
        printSpyEntry(pid, "cwd", target);
    }

    // txt
    snprintf(linkPath, sizeof(linkPath), "/proc/%d/exe", pid);
    if((len = readlink(linkPath, target, sizeof(target)-1)) != -1) {
        target[len] = '\0';
        printSpyEntry(pid, "txt", target);
    }

    // mem
    snprintf(linkPath, sizeof(linkPath), "/proc/%d/maps", pid);
    FILE* f = fopen(linkPath, "r");
    if(f) {
        char* memList[4096];
        int memCount = 0;
        char line[2048];
        while(fgets(line, sizeof(line), f)) {
            char* slash = strchr(line, '/');
            if(slash) {
                slash[strcspn(slash, "\n")] = '\0'; // trim newline
                int unique = 1;
                for(int i=0; i<memCount; i++) {
                    if(strcmp(memList[i], slash) == 0) {
                        unique = 0;
                        break;
                    }
                }
                if(unique && memCount < 4096) {
                    memList[memCount++] = strdup(slash);
                    printSpyEntry(pid, "mem", slash);
                }
            }
        }
        fclose(f);
        for(int i=0; i<memCount; i++) free(memList[i]);
    }

    // fds
    snprintf(linkPath, sizeof(linkPath), "/proc/%d/fd", pid);
    DIR* dir = opendir(linkPath);
    if(dir) {
        struct dirent* entry;
        while((entry = readdir(dir)) != NULL) {
            if(entry->d_name[0] == '.') continue;
            
            char fdPath[1024];
            snprintf(fdPath, sizeof(fdPath), "/proc/%d/fd/%s", pid, entry->d_name);
            if((len = readlink(fdPath, target, sizeof(target)-1)) != -1) {
                target[len] = '\0';
                printSpyEntry(pid, entry->d_name, target);
            }
        }
        closedir(dir);
    }
}
