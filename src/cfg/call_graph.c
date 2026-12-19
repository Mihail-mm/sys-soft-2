#include "internal.h"
#include "cfg/call_graph.h"
#include <string.h>

static bool local_name(const Function *fn, const char *name) {
    for (Variable *v = fn->parameters; v; v = v->next)
        if (!strcmp(v->name, name)) return true;
    for (Variable *v = fn->locals; v; v = v->next)
        if (!strcmp(v->name, name)) return true;
    return false;
}

static void visit(Analysis *a, const Function *fn, const Operation *op) {
    if (!op || a->out_of_memory) return;
    for (size_t i = 0; i < op->count; ++i) visit(a, fn, op->operands[i]);
    if (op->kind != OP_CALL) return;

    const Operation *target = op->operands[0];
    const char *name = target->kind == OP_VARIABLE && !local_name(fn, target->text)
        ? target->text : "<indirect>";
    Function *callee = find_function(a, name);
    if (callee) {
        size_t argc = 0;
        for (Variable *v = callee->parameters; v; v = v->next) ++argc;
        if (argc != op->count - 1)
            report(a, fn->file, op->position, false, "wrong argument count", name);
    }

    CallEdge *edge = a->calls;
    while (edge && (edge->caller != fn || strcmp(edge->name, name))) edge = edge->next;
    if (!edge) {
        edge = allocate(a, sizeof *edge);
        if (!edge) return;
        edge->caller = fn;
        edge->callee = callee;
        edge->name = name;
        edge->next = a->calls;
        a->calls = edge;
    }
    CallSite *site = allocate(a, sizeof *site);
    if (!site) return;
    site->position = op->position;
    site->next = edge->sites;
    edge->sites = site;
    ++edge->count;
}

void build_calls(Analysis *a) {
    for (Function *fn = a->functions; fn; fn = fn->next) {
        for (BasicBlock *b = fn->cfg.entry; b; b = b->list_next) {
            for (Operation *op = b->first; op; op = op->next) visit(a, fn, op);
            visit(a, fn, b->condition);
        }
    }
}
