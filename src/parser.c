#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "../include/lexer.h"
#include "../include/parser.h"

int parseInput(token* tokens, int len) {
    if(len == 0) return 1;
    if(len == 1 && tokens[0].type == TOK_END) return 1;
    if(tokens[0].type != TOK_WORD) return 0;

    for(int i=1; i<len-1; i++) {
        if(tokens[i].type == TOK_WORD) continue;
        else if(tokens[i].type == OP_AMP) {
            if(i+1 >= len-1) continue;
            else if(tokens[i+1].type == TOK_WORD) continue;
            else return 0;
        } else {
            if(i+1 >= len-1) return 0;
            else if(tokens[i+1].type == TOK_WORD) continue;
            else return 0;
        }
    }

    return 1;
}