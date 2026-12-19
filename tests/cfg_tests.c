#include "cfg/call_graph.h"
#include "lang/parser.h"
#include <string.h>
#undef NDEBUG
#include <assert.h>

static void check_flow(const char *text, void (*check)(const Analysis *, BasicBlock *)) {
    ParseResult tree = parse(text);
    assert(!tree.errors && !tree.out_of_memory);
    SourceFile file = {"flow.txt", tree.tree};
    Analysis a = analyze(&file, 1);
    assert(!a.failed);
    ControlFlowGraph cfg = a.functions->cfg;
    size_t count = 0;
    for (BasicBlock *b = cfg.entry; b; b = b->list_next) {
        assert(b->id == count++);
        if (b == cfg.exit) assert(!b->next && !b->condition);
        else if (b->condition) assert(b->on_true && b->on_false && !b->next);
        else assert(b->next);
    }
    assert(count == cfg.count);
    check(&a, cfg.entry->next);
    free_analysis(&a);
    free_result(&tree);
}

static void nested(const Analysis *a, BasicBlock *outer) {
    BasicBlock *inner = outer->on_true;
    BasicBlock *inc = inner->on_true;
    assert(inc->next == outer);
    assert(inner->on_false->on_true == inner);
    assert(inner->on_false->on_false == inc);
    assert(outer->on_false == a->functions->cfg.exit);
}

static void until(const Analysis *a, BasicBlock *body) {
    assert(body->first->kind == OP_ASSIGN);
    assert(body->first->operands[1]->kind == OP_BINARY);
    assert(body->on_true == a->functions->cfg.exit);
    assert(body->on_false == body);
}

static void conditions(const Analysis *a, BasicBlock *x) {
    BasicBlock *y = x->on_true, *z = x->on_false;
    assert(y->on_false == z && y->on_true == z->on_true);
    assert(z->on_false == a->functions->cfg.exit);
    assert(y->on_true->first->kind == OP_CALL);
}

static void unreachable(const Analysis *a, BasicBlock *first) {
    assert(a->issues && a->issues->warning);
    assert(first == a->functions->cfg.exit);
    assert(!a->calls);
}

static void operations(const Analysis *a, BasicBlock *b) {
    Operation *write = b->first;
    assert(write->kind == OP_ASSIGN && write->count == 2);
    Operation *dst = write->operands[0], *sum = write->operands[1];
    assert(dst->kind == OP_INDEX && dst->count == 2);
    assert(dst->operands[0]->kind == OP_GET && dst->operands[1]->kind == OP_GET);
    assert(!strcmp(dst->operands[0]->operands[0]->text, "arr"));
    assert(sum->kind == OP_BINARY && !strcmp(sum->text, "+"));
    assert(sum->operands[0]->kind == OP_GET && sum->operands[0]->operands[0]->kind == OP_INDEX);
    Operation *call = sum->operands[1];
    assert(call->kind == OP_CALL && call->count == 2);
    assert(call->operands[0]->kind == OP_VARIABLE && call->operands[1]->kind == OP_GET);
    assert(a->calls && !strcmp(a->calls->name, "f"));
    assert(write->next->operands[0]->kind == OP_VARIABLE);
    assert(write->next->operands[1]->kind == OP_UNARY);
    assert(write->next->operands[1]->operands[0]->kind == OP_GET);
}

int main(void) {
    check_flow("method main(arr, i, x) begin arr[i] := arr[0] + f(x); x := -i; end;", operations);
    check_flow("method f() begin while x do begin "
               "repeat if y then break; else work(); while z; i := i+1; end; end;", nested);
    check_flow("method f() begin repeat i := i+1; until i>4; end;", until);
    check_flow("method f() begin if x && y || z then print(1); end;", conditions);
    check_flow("method f() begin repeat begin break; dead(); end; until skip(); end;", unreachable);

    ParseResult main_tree = parse("method f(n: int): int; method main() begin f(f(1)); end;");
    ParseResult other = parse("method f(x) begin f := f(x-1); end;");
    SourceFile files[] = {{"main.txt", main_tree.tree}, {"other.txt", other.tree}};
    Analysis a = analyze(files, 2);
    assert(!a.failed && !a.issues);
    size_t edges = 0;
    for (CallEdge *e = a.calls; e; e = e->next) {
        assert(e->callee && !strcmp(e->callee->file, "other.txt"));
        assert(e->callee->parameters->type && e->callee->return_type);
        assert(e->count == (e->caller == e->callee ? 1 : 2));
        ++edges;
    }
    assert(edges == 2);
    free_analysis(&a);
    free_result(&other);
    free_result(&main_tree);

    ParseResult errors = parse("method f(x: int); method f(x: string); "
                               "method main() begin break; f(); 1 := 0; end;");
    assert(!errors.errors);
    SourceFile input = {"errors.txt", errors.tree};
    Analysis bad = analyze(&input, 1);
    assert(bad.failed);
    size_t count = 0;
    for (Issue *e = bad.issues; e; e = e->next) {
        assert(e->position.line == 1 && e->position.column > 0);
        ++count;
    }
    assert(count == 4);
    free_analysis(&bad);
    free_result(&errors);
    return 0;
}
