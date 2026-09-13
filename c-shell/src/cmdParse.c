#include "../include/cmdParse.h"
#include <stdlib.h>
#include <string.h>

command *parseCommandTokens(token *tokens, int len) {
    command *cmd = malloc(sizeof(command));
    cmd->argv = malloc(sizeof(char *) * len);
    cmd->argc = 0;
    cmd->input_files = malloc(sizeof(char *) * len);
    cmd->inputLen = 0;
    cmd->output_files = malloc(sizeof(char *) * len);
    cmd->output_modes = malloc(sizeof(int) * len);
    cmd->outputLen = 0;

    int j = 0;
    while(j < len) {
        if(tokens[j].type == TOK_END) {
            j++;
            continue;
        }
        if(tokens[j].type == OP_LT) {
            j++;
            if(j < len && tokens[j].type == TOK_WORD) {
                int l = strlen(tokens[j].val) + 1;
                cmd->input_files[cmd->inputLen] = malloc(l * sizeof(char));
                strcpy(cmd->input_files[cmd->inputLen], tokens[j].val);
                cmd->inputLen++;
                j++;
            }
        } else if(tokens[j].type == OP_GT || tokens[j].type == OP_GTGT) {
            tokentype prevType = tokens[j].type;
            j++;
            if(j < len && tokens[j].type == TOK_WORD) {
                int l = strlen(tokens[j].val) + 1;
                cmd->output_files[cmd->outputLen] = malloc(l * sizeof(char));
                strcpy(cmd->output_files[cmd->outputLen], tokens[j].val);
                cmd->output_modes[cmd->outputLen] = (prevType == OP_GT) ? 0 : 1;
                cmd->outputLen++;
                j++;
            }
        } else if(tokens[j].type == TOK_WORD) {
            int l = strlen(tokens[j].val) + 1;
            cmd->argv[cmd->argc] = malloc(sizeof(char) * l);
            strcpy(cmd->argv[cmd->argc], tokens[j].val);
            j++;
            cmd->argc++;
        } else j++;
    }
    cmd->argv[cmd->argc] = NULL;
    return cmd;
}

void freeCommand(command *cmd) {
    if(!cmd) return;
    for(int j = 0; j < cmd->argc; j++) free(cmd->argv[j]);
    for(int j = 0; j < cmd->inputLen; j++) free(cmd->input_files[j]);
    for(int j = 0; j < cmd->outputLen; j++) free(cmd->output_files[j]);
    free(cmd->argv);
    free(cmd->input_files);
    free(cmd->output_files);
    free(cmd->output_modes);
    free(cmd);
}
