#ifndef CMDPARSE_H
#define CMDPARSE_H

#include "../include/lexer.h"
#include "../include/cmdExecute.h"

command *parseCommandTokens(token *tokens, int len);
void freeCommand(command *cmd);

#endif
