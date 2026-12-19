#include "lang/parser.h"
#include <stdlib.h>

const char *node_kind_name(NodeKind kind) {
    static const char *const names[] = {
        [NK_SOURCE] = "Source",
        [NK_FUNC_DEF] = "FuncDef",
        [NK_PROTOTYPE] = "Prototype",
        [NK_ARGS] = "Args",
        [NK_ARG] = "Arg",
        [NK_RETURN_TYPE] = "ReturnType",
        [NK_BODY] = "Body",
        [NK_VARIABLES] = "Variables",
        [NK_DECLARATION] = "Declaration",
        [NK_NAME] = "Name",
        [NK_BUILTIN_TYPE] = "BuiltinType",
        [NK_CUSTOM_TYPE] = "CustomType",
        [NK_ARRAY_TYPE] = "ArrayType",
        [NK_IF] = "If",
        [NK_LOOP] = "Loop",
        [NK_REPEAT] = "Repeat",
        [NK_BREAK] = "Break",
        [NK_EXPR_STATEMENT] = "ExprStatement",
        [NK_BLOCK] = "Block",
        [NK_BINARY] = "Binary",
        [NK_UNARY] = "Unary",
        [NK_BRACES] = "Braces",
        [NK_CALL] = "Call",
        [NK_CALL_ARGS] = "CallArgs",
        [NK_INDEX] = "Index",
        [NK_INDICES] = "Indices",
        [NK_PLACE] = "Place",
        [NK_BOOL] = "Bool",
        [NK_STRING] = "String",
        [NK_CHAR] = "Char",
        [NK_HEX] = "Hex",
        [NK_BITS] = "Bits",
        [NK_DEC] = "Dec",
        [NK_ERROR] = "Error",
    };
    return names[kind];
}

void free_result(ParseResult *result) {
    while (result->nodes) {
        Node *node = result->nodes;
        result->nodes = node->allocated_next;
        free(node->children);
        free(node);
    }
    while (result->errors) {
        Diagnostic *error = result->errors;
        result->errors = error->next;
        free(error);
    }
    *result = (ParseResult){0};
}
