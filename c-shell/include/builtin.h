#ifndef BUILTIN_H
#define BUILTIN_H

#include "cmdExecute.h"

int isBuiltinCommand(command *cmd);
void runBuiltinCommand(command *cmd);

#endif // BUILTIN_H
