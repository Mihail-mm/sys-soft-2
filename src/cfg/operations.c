#include "internal.h"
#include <string.h>

typedef enum { VALUE, DESTINATION, CALLEE } Context;

static Operation *convert(Analysis *a, const Function *fn, const Node *node, Context context) {
    if (node->kind == NK_BRACES) return convert(a, fn, node->children[0], context);
    OpKind kind;
    size_t count = node->count;
    switch (node->kind) {
        case NK_BINARY:
            kind = !strcmp(node->text, ":=") ? OP_ASSIGN : OP_BINARY;
            break;
        case NK_UNARY: kind = OP_UNARY; break;
        case NK_PLACE: kind = OP_VARIABLE; break;
        case NK_CALL:
        case NK_INDEX:
            kind = node->kind == NK_CALL ? OP_CALL : OP_INDEX;
            count = 1 + node->children[1]->count;
            if (kind == OP_INDEX && count == 1)
                report(a, fn->file, node->position, false, "missing array index", NULL);
            break;
        case NK_BOOL: case NK_STRING: case NK_CHAR:
        case NK_HEX: case NK_BITS: case NK_DEC:
            kind = OP_CONSTANT;
            break;
        default:
            report(a, fn->file, node->position, false, "invalid expression", NULL);
            return NULL;
    }

    Operation *op = allocate(a, sizeof *op + count * sizeof *op->operands);
    if (!op) return NULL;
    op->kind = kind;
    op->text = node->text;
    op->position = node->position;
    op->count = count;
    if (kind == OP_CONSTANT) op->literal = node->kind;
    for (size_t i = 0; i < count; ++i) {
        const Node *child = (kind == OP_CALL || kind == OP_INDEX) && i
            ? node->children[1]->children[i - 1] : node->children[i];
        Context use = VALUE;
        if (i == 0 && kind == OP_ASSIGN) use = DESTINATION;
        if (i == 0 && kind == OP_CALL) use = CALLEE;
        op->operands[i] = convert(a, fn, child, use);
        if (!op->operands[i]) return NULL;
    }
    if (kind == OP_ASSIGN && op->operands[0]->kind != OP_VARIABLE && op->operands[0]->kind != OP_INDEX)
        report(a, fn->file, op->position, false, "left side of := is not assignable", NULL);
    if (context == DESTINATION || (context == CALLEE && kind == OP_VARIABLE)) return op;
    if (kind != OP_VARIABLE && kind != OP_INDEX) return op;

    Operation *get = allocate(a, sizeof *get + sizeof *get->operands);
    if (!get) return NULL;
    get->kind = OP_GET;
    get->position = op->position;
    get->count = 1;
    get->operands[0] = op;
    return get;
}

Operation *lower(Analysis *a, const Function *fn, const Node *node) {
    return convert(a, fn, node, VALUE);
}
