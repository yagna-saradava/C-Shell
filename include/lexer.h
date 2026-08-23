#ifndef LEXER_H
#define LEXER_H

typedef enum {
    OP_PIPE,    //0
    OP_AMP,     //1
    OP_SEMI,    //2
    OP_LT,      //3
    OP_GT,      //4
    OP_GTGT,    //5
    TOK_WORD,   //6
    TOK_END     //7
} tokentype;

typedef enum {
    NORMAL,
    SINGLE,
    DOUBLE,
    ESCAPE
} state;

typedef struct token {
    tokentype type;
    char* val;
} token;

token* lexerTokens(const char* string, int* returnSize);
extern state curState;

#endif
