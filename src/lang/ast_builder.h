#pragma once

#include "lang/parser.h"

typedef struct {
    SourcePosition comment;
    int line, column;
    ParseResult result;
    Diagnostic *last_error;
} Parser;

typedef struct {
    const char *start;
    size_t length;
} Token;

Node *make_node(Parser *p, NodeKind kind, SourcePosition pos, Token token);
Node *attach(Parser *p, Node *parent, Node *child, const char *role);
Node *binary(Parser *p, SourcePosition pos, Token op, Node *lhs, Node *rhs);
