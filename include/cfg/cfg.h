#pragma once

#include "lang/ast.h"
#include <stdbool.h>

typedef struct {
    const char *name;
    const Node *tree;
} SourceFile;

typedef enum {
    OP_ASSIGN, OP_BINARY, OP_UNARY, OP_CALL, OP_INDEX, OP_VARIABLE, OP_GET, OP_CONSTANT
} OpKind;

typedef struct Operation {
    OpKind kind;
    NodeKind literal;
    SourcePosition position;
    const char *text;
    struct Operation *next;
    size_t count;
    struct Operation *operands[];
} Operation;

typedef struct BasicBlock {
    size_t id;
    Operation *first, *last, *condition;
    struct BasicBlock *next, *on_true, *on_false;
    struct BasicBlock *list_next;
} BasicBlock;

typedef struct {
    BasicBlock *entry, *exit, *last;
    size_t count;
} ControlFlowGraph;

typedef struct Variable {
    const char *name;
    const Node *type;
    SourcePosition position;
    struct Variable *next;
} Variable;

typedef struct Function {
    const char *name, *file;
    SourcePosition position;
    Variable *parameters, *locals;
    const Node *return_type, *body;
    ControlFlowGraph cfg;
    struct Function *next;
} Function;

typedef struct Issue {
    const char *file, *message, *name;
    SourcePosition position;
    bool warning;
    struct Issue *next;
} Issue;

typedef struct {
    Function *functions;
    Issue *issues, *last_issue;
    struct CallEdge *calls;
    struct Allocation *storage;
    bool failed, out_of_memory;
} Analysis;

// Source names and ASTs must remain alive until free_analysis.
Analysis analyze(const SourceFile *files, size_t count);
void free_analysis(Analysis *analysis);
