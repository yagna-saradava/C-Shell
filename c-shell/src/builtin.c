#include "../include/builtin.h"
#include "../include/hop.h"
#include "../include/locate.h"
#include "../include/peek.h"
#include "../include/reveal.h"
#include "../include/resume.h"
#include "../include/ping.h"
#include "../include/spy.h"
#include "../include/snoop.h"
#include "../include/backgroundExec.h"
#include <string.h>

int isBuiltinCommand(command *cmd) {
    if(
        cmd->argc > 0 && cmd->argv[0] != NULL && (
            !strcmp(cmd->argv[0], "hop") || 
            !strcmp(cmd->argv[0], "reveal") ||
            !strcmp(cmd->argv[0], "peek") || 
            !strcmp(cmd->argv[0], "locate") ||
            !strcmp(cmd->argv[0], "activities") ||
            !strcmp(cmd->argv[0], "resume") ||
            !strcmp(cmd->argv[0], "ping") ||
            !strcmp(cmd->argv[0], "spy") ||
            !strcmp(cmd->argv[0], "snoop")
	    )
    ) return 1;
    else return 0;
}

void runBuiltinCommand(command *cmd) {
    if(!strcmp(cmd->argv[0], "hop")) processHop(cmd->argc, cmd->argv);
    else if(!strcmp(cmd->argv[0], "reveal")) processReveal(cmd->argc, cmd->argv);
    else if(!strcmp(cmd->argv[0], "peek")) processPeek(cmd->argc, cmd->argv);
    else if(!strcmp(cmd->argv[0], "locate")) processLocate(cmd->argc, cmd->argv);
    else if(!strcmp(cmd->argv[0], "activities")) processActivities();
    else if(!strcmp(cmd->argv[0], "resume")) processResume(cmd->argc, cmd->argv);
    else if(!strcmp(cmd->argv[0], "ping")) processPing(cmd->argc, cmd->argv);
    else if(!strcmp(cmd->argv[0], "spy")) processSpy(cmd->argc, cmd->argv);
    else if(!strcmp(cmd->argv[0], "snoop")) processSnoop(cmd->argc, cmd->argv);
}
