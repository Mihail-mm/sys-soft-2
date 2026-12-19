#include "internal.h"
#include <string.h>

typedef struct {
    Analysis *analysis;
    Function *fn;
} Builder;

static BasicBlock *new_block(Builder *b) {
    return allocate(b->analysis, sizeof(BasicBlock));
}

static void branch(Builder *b, BasicBlock *at, const Node *expr, BasicBlock *yes, BasicBlock *no) {
    if (b->analysis->out_of_memory) return;
    if (expr->kind == NK_BRACES) {
        branch(b, at, expr->children[0], yes, no);
    } else if (expr->kind == NK_BINARY && !strcmp(expr->text, "&&")) {
        BasicBlock *rhs = new_block(b);
        branch(b, at, expr->children[0], rhs, no);
        branch(b, rhs, expr->children[1], yes, no);
    } else if (expr->kind == NK_BINARY && !strcmp(expr->text, "||")) {
        BasicBlock *rhs = new_block(b);
        branch(b, at, expr->children[0], yes, rhs);
        branch(b, rhs, expr->children[1], yes, no);
    } else {
        at->condition = lower(b->analysis, b->fn, expr);
        at->on_true = yes;
        at->on_false = no;
    }
}

// A null continuation means every path has already jumped out of this statement.
static BasicBlock *statement(Builder *b, BasicBlock *at, const Node *node, BasicBlock *leave) {
    Analysis *a = b->analysis;
    if (!at || a->out_of_memory) return NULL;
    Node **child = node->children;
    switch (node->kind) {
        case NK_BLOCK:
            for (size_t i = 0; i < node->count; ++i) {
                if (!at) {
                    report(a, b->fn->file, child[i]->position, true, "unreachable code", NULL);
                    break;
                }
                at = statement(b, at, child[i], leave);
            }
            return at;
        case NK_EXPR_STATEMENT: {
            Operation *op = lower(a, b->fn, child[0]);
            if (!op) return at;
            if (at->last) at->last->next = op;
            else at->first = op;
            at->last = op;
            return at;
        }
        case NK_BREAK:
            if (!leave) {
                report(a, b->fn->file, node->position, false, "break outside loop", NULL);
                return at;
            }
            at->next = leave;
            return NULL;
        case NK_IF: {
            BasicBlock *yes = new_block(b), *no = new_block(b);
            branch(b, at, child[0], yes, no);
            BasicBlock *then_end = statement(b, yes, child[1], leave);
            BasicBlock *else_end = node->count == 3 ? statement(b, no, child[2], leave) : no;
            if (!then_end) return else_end;
            if (!else_end) return then_end;
            BasicBlock *join = new_block(b);
            then_end->next = else_end->next = join;
            return join;
        }
        case NK_LOOP: {
            BasicBlock *test = new_block(b), *body = new_block(b), *after = new_block(b);
            at->next = test;
            branch(b, test, child[0], body, after);
            BasicBlock *end = statement(b, body, child[1], after);
            if (end) end->next = test;
            return after;
        }
        case NK_REPEAT: {
            BasicBlock *body = new_block(b), *after = new_block(b);
            at->next = body;
            BasicBlock *end = statement(b, body, child[0], after);
            if (end) {
                bool until = !strcmp(node->text, "until");
                branch(b, end, child[1], until ? after : body, until ? body : after);
            }
            return after;
        }
        default:
            report(a, b->fn->file, node->position, false, "invalid statement", NULL);
            return at;
    }
}

static void enqueue(ControlFlowGraph *cfg, BasicBlock **target) {
    BasicBlock *block = *target;
    while (block->next && !block->first && !block->condition) block = block->next;
    *target = block;
    if (block == cfg->exit || block->id) return;
    block->id = cfg->count++;
    cfg->last->list_next = block;
    cfg->last = block;
}

void build_cfg(Analysis *a, Function *fn) {
    Builder b = {a, fn};
    ControlFlowGraph *cfg = &fn->cfg;
    cfg->entry = new_block(&b);
    cfg->exit = new_block(&b);
    BasicBlock *start = new_block(&b);
    if (a->out_of_memory) return;
    cfg->entry->next = start;
    BasicBlock *end = statement(&b, start, fn->body, NULL);
    if (a->out_of_memory) return;
    if (end) end->next = cfg->exit;

    cfg->count = 1;
    cfg->last = cfg->entry;
    for (BasicBlock *block = cfg->entry; block; block = block->list_next) {
        if (block->next) enqueue(cfg, &block->next);
        if (block->condition) {
            enqueue(cfg, &block->on_true);
            enqueue(cfg, &block->on_false);
        }
    }
    cfg->last->list_next = cfg->exit;
    cfg->exit->id = cfg->count++;
    cfg->last = cfg->exit;
}
