#include "ast_builder.h"
#include <stdlib.h>
#include <string.h>

Node *make_node(Parser *p, NodeKind kind, SourcePosition pos, Token token) {
    Node *node = malloc(sizeof(Node) + token.length + 1);
    if (!node) {
        p->result.out_of_memory = 1;
        return NULL;
    }
    *node = (Node){.kind = kind, .position = pos, .allocated_next = p->result.nodes};
    p->result.nodes = node;
    if (token.length) memcpy(node->text, token.start, token.length);
    node->text[token.length] = '\0';
    return node;
}

Node *attach(Parser *p, Node *parent, Node *child, const char *role) {
    if (!parent || !child) return parent;
    if (parent->count == parent->capacity) {
        size_t capacity = parent->capacity ? parent->capacity * 2 : 1;
        Node **children = realloc(parent->children, capacity * sizeof *children);
        if (!children) {
            p->result.out_of_memory = 1;
            return parent;
        }
        parent->capacity = capacity;
        parent->children = children;
    }
    child->role = role;
    parent->children[parent->count++] = child;
    return parent;
}

Node *binary(Parser *p, SourcePosition pos, Token op, Node *lhs, Node *rhs) {
    Node *node = make_node(p, NK_BINARY, pos, op);
    attach(p, node, lhs, "lhs");
    return attach(p, node, rhs, "rhs");
}
