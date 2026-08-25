#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <time.h>
#include "../include/hop.h"
#include "../include/lexer.h"
#include "../include/prompt_input.h"

#define HISTORY_FILE ".hop_history"

static void update_frecency(const char* path) {
    char history_path[2048];
    snprintf(history_path, sizeof(history_path), "%s/%s", shell.home, HISTORY_FILE);
    
    FrecencyEntry entries[1000];
    int count=0;
    
    // load data from file into memory
    FILE* f = fopen(history_path, "r");
    if(f) {
        while(count<1000 && fscanf(f, "%1023s %d %lld", entries[count].path, &entries[count].freq, &entries[count].last_visit) == 3) {
            count++;
        }
        fclose(f);
    }
    
    // if path is already there in list then inc its freq
    int found=0;
    long long current_time=(long long)time(NULL);
    for(int i=0; i<count; i++) {
        if(!strcmp(entries[i].path, path)) {
            entries[i].freq++;
            entries[i].last_visit=current_time;
            found=1;
            break;
        }
    }
    
    // else add new entry
    if(!found && count<999) {
        strcpy(entries[count].path, path);
        entries[count].freq=1;
        entries[count].last_visit=current_time;
        count++;
    }
    
    // write back to file
    f = fopen(history_path, "w");
    if(f) {
        for(int i=0; i<count; i++) {
            fprintf(f, "%s %d %lld\n", entries[i].path, entries[i].freq, entries[i].last_visit);
        }
        fclose(f);
    }
}

static char* get_frecency_match(const char* name) {
    char history_path[2048];
    snprintf(history_path, sizeof(history_path), "%s/%s", shell.home, HISTORY_FILE);
    
    FILE* f = fopen(history_path, "r");
    if(!f) return NULL;
    
    static char best_match[1024];
    best_match[0] = '\0';
    double bestFrecency = -1;
    
    char path[1024];
    int freq;
    long long last_visit;
    long long current_time = (long long)time(NULL);
    
    while(fscanf(f, "%1023s %d %lld", path, &freq, &last_visit) == 3) {
        if(strstr(path, name) && !access(path, F_OK)) {
            long long diff = current_time - last_visit;
            double frecency = freq;
            if(diff < 60*60) frecency = freq*4;
            else if(diff < 24*60*60) frecency = freq*2;
            else if(diff < 7*24*60*60) frecency = freq/2.0;
            else frecency = freq/4.0;
            
            if(frecency > bestFrecency || (frecency==bestFrecency && strcmp(path, best_match)<0)) {
                bestFrecency = frecency;
                strcpy(best_match, path);
            }
        }
    }
    fclose(f);
    
    if(bestFrecency >= 0) return best_match;
    else return NULL;
}

static void hop_to(const char* dest) {
    char curr[1024];
    getcwd(curr, sizeof(curr));

    chdir(dest);
    strcpy(shell.preDir, curr);
    shell.hasPre = 1;
    
    char new_curr[1024];
    getcwd(new_curr, sizeof(new_curr));
    update_frecency(new_curr);
}

void processHop(int argc, char** argv) {
    if(argc <= 1 || argv[1] == NULL) {
        hop_to(shell.home);
        return;
    }
    for(int i=1; i<argc; i++) {
        const char* arg = argv[i];
        if(arg == NULL) break;

        if(strcmp(arg, "~") == 0) hop_to(shell.home);
        else if(strcmp(arg, ".") == 0) hop_to(".");
        else if(strcmp(arg, "..") == 0) hop_to("..");
        else if(strcmp(arg, "-") == 0 && shell.hasPre) hop_to(shell.preDir);
        else {
            if(access(arg, F_OK) == 0) hop_to(arg);
            else {
                char* match = get_frecency_match(arg);
                if(match) hop_to(match);
                else {
                    printf("hop: no such directory\n");
                    break;
                }
            }
        }
    }
}
