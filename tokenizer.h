#pragma once


#include "common.h"
#include "strview.h"


typedef enum {
    TOKEN_EOF = 0,
    TOKEN_IDENTIFIER,
    TOKEN_NUMBER,
    TOKEN_STRING,
    TOKEN_COMPARISON, // == != < > <= >=
    TOKEN_WHILE,
    TOKEN_SEMICOLON = ';',
    TOKEN_ASSIGN = '=',
    TOKEN_PLUS = '+',
    TOKEN_MINUS = '-',
    TOKEN_MULTIPLY = '*',
    TOKEN_DIVIDE = '/',
    TOKEN_EXCLAMATION = '!',
    TOKEN_LPAREN = '(',
    TOKEN_RPAREN = ')',
    TOKEN_LBRACE = '{',
    TOKEN_RBRACE = '}',
    TOKEN_LBRACKET = '[',
    TOKEN_RBRACKET = ']',
    TOKEN_COMMA = ',',
    TOKEN_DOT = '.',
} TokenType;

typedef struct {
    strview_t text;
    u32 line;
    u16 column;
    u8 tok_type;
} Token;


extern Token current_token;
extern Token prev_token;

void tokenizer_init(char const *source_code);
bool tokenizer_next_token(void); // Returns false on error.

// Consumes the current token if its type matches, otherwise returns false.
// bool tokenizer_consume(TokenType expected_type);

// char const *tokenizer_get_name_from_type(TokenType t);
