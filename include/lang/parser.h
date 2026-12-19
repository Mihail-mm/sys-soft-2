#pragma once

#include "lang/ast.h"

typedef struct Diagnostic {
    SourcePosition position;
    struct Diagnostic *next;
    char message[];
} Diagnostic;

typedef struct {
    Node *tree, *nodes;
    Diagnostic *errors;
    int out_of_memory;
} ParseResult;

ParseResult parse(const char *source);
void free_result(ParseResult *result);
