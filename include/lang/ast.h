#pragma once

#include <stddef.h>

typedef enum {
    NK_SOURCE,
    NK_FUNC_DEF,
    NK_PROTOTYPE,
    NK_ARGS,
    NK_ARG,
    NK_RETURN_TYPE,
    NK_BODY,
    NK_VARIABLES,
    NK_DECLARATION,
    NK_NAME,
    NK_BUILTIN_TYPE,
    NK_CUSTOM_TYPE,
    NK_ARRAY_TYPE,
    NK_IF,
    NK_LOOP,
    NK_REPEAT,
    NK_BREAK,
    NK_EXPR_STATEMENT,
    NK_BLOCK,
    NK_BINARY,
    NK_UNARY,
    NK_BRACES,
    NK_CALL,
    NK_CALL_ARGS,
    NK_INDEX,
    NK_INDICES,
    NK_PLACE,
    NK_BOOL,
    NK_STRING,
    NK_CHAR,
    NK_HEX,
    NK_BITS,
    NK_DEC,
    NK_ERROR,
} NodeKind;

typedef struct {
    int line, column;
} SourcePosition;

typedef struct Node {
    NodeKind kind;
    SourcePosition position;
    const char *role;
    struct Node **children;
    size_t count, capacity;
    struct Node *allocated_next;
    char text[];
} Node;

const char *node_kind_name(NodeKind kind);
