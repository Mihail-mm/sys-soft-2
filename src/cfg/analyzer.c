#include "internal.h"
#include <stdlib.h>
#include <string.h>

typedef struct Allocation {
    struct Allocation *next;
    max_align_t data[];
} Allocation;

void *allocate(Analysis *a, size_t size) {
    if (a->out_of_memory) return NULL;
    Allocation *item = calloc(1, sizeof *item + size);
    if (!item) {
        a->failed = a->out_of_memory = true;
        return NULL;
    }
    item->next = a->storage;
    a->storage = item;
    return item->data;
}

void free_analysis(Analysis *a) {
    while (a->storage) {
        Allocation *item = a->storage;
        a->storage = item->next;
        free(item);
    }
    *a = (Analysis){0};
}

void report(Analysis *a, const char *file, SourcePosition pos, bool warning,
            const char *message, const char *name) {
    Issue *issue = allocate(a, sizeof *issue);
    if (!issue) return;
    *issue = (Issue){file, message, name, pos, warning, NULL};
    if (a->last_issue) a->last_issue->next = issue;
    else a->issues = issue;
    a->last_issue = issue;
    if (!warning) a->failed = true;
}

Function *find_function(Analysis *a, const char *name) {
    for (Function *f = a->functions; f; f = f->next)
        if (!strcmp(f->name, name)) return f;
    return NULL;
}

static bool compatible(const Node *x, const Node *y) {
    if (!x || !y) return true;
    if (x->kind != y->kind || strcmp(x->text, y->text)) return false;
    return x->kind != NK_ARRAY_TYPE || compatible(x->children[0], y->children[0]);
}

static bool same_signature(const Function *x, const Function *y) {
    const Variable *p = x->parameters, *q = y->parameters;
    while (p && q) {
        if (!compatible(p->type, q->type)) return false;
        p = p->next;
        q = q->next;
    }
    return !p && !q && compatible(x->return_type, y->return_type);
}

static void declare(Analysis *a, Function *fn, const Node *name, const Node *type) {
    Variable **slot = &fn->parameters;
    for (int list = 0; list < 2; ++list) {
        if (list) slot = &fn->locals;
        while (*slot) {
            if (!strcmp((*slot)->name, name->text)) {
                report(a, fn->file, name->position, false, "duplicate variable or parameter", name->text);
                return;
            }
            slot = &(*slot)->next;
        }
        if (name->kind == NK_ARG) break;
    }
    Variable *var = allocate(a, sizeof *var);
    if (!var) return;
    *var = (Variable){name->text, type, name->position, NULL};
    *slot = var;
}

static void collect(Analysis *a, const char *file, const Node *def) {
    Function fn = {.name = def->text, .file = file, .position = def->position};
    const Node *args = def->children[0];
    for (size_t i = 0; i < args->count; ++i) {
        const Node *arg = args->children[i];
        declare(a, &fn, arg, arg->count ? arg->children[0] : NULL);
    }
    if (def->count > 1 && def->children[1]->kind == NK_RETURN_TYPE)
        fn.return_type = def->children[1]->children[0];

    if (def->kind == NK_FUNC_DEF) {
        const Node *body = def->children[def->count - 1];
        fn.body = body->children[body->count - 1];
        if (body->children[0]->kind == NK_VARIABLES) {
            const Node *vars = body->children[0];
            for (size_t i = 0; i < vars->count; ++i) {
                const Node *decl = vars->children[i];
                size_t n = decl->count;
                const Node *type = NULL;
                if (n && decl->children[n - 1]->kind != NK_NAME) type = decl->children[--n];
                if (!n) report(a, file, decl->position, false, "empty declaration", NULL);
                for (size_t j = 0; j < n; ++j) declare(a, &fn, decl->children[j], type);
            }
        }
    }

    Function *old = find_function(a, fn.name);
    if (!old) {
        Function *item = allocate(a, sizeof *item);
        if (!item) return;
        fn.next = a->functions;
        *item = fn;
        a->functions = item;
    } else if (old->body && fn.body) {
        report(a, file, fn.position, false, "duplicate method", fn.name);
    } else if (!same_signature(old, &fn)) {
        report(a, file, fn.position, false, "conflicting signature", fn.name);
    } else {
        if (fn.body) {
            fn.next = old->next;
            Function previous = *old;
            *old = fn;
            fn = previous;
        }
        if (!old->return_type) old->return_type = fn.return_type;
        Variable *param = old->parameters;
        for (Variable *v = fn.parameters; v; v = v->next, param = param->next)
            if (!param->type) param->type = v->type;
    }
}

Analysis analyze(const SourceFile *files, size_t count) {
    Analysis a = {0};
    for (size_t i = 0; i < count; ++i) {
        const Node *root = files[i].tree;
        for (size_t j = 0; j < root->count; ++j) {
            const Node *def = root->children[j];
            if (def->kind == NK_FUNC_DEF || def->kind == NK_PROTOTYPE)
                collect(&a, files[i].name, def);
        }
    }
    for (Function *fn = a.functions; fn && !a.out_of_memory; fn = fn->next)
        if (fn->body) build_cfg(&a, fn);
    if (!a.out_of_memory) build_calls(&a);
    return a;
}
