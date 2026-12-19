#include "lang/parser.h"
#include <string.h>
#undef NDEBUG
#include <assert.h>

static Node *block(ParseResult *r) {
    Node *method = r->tree->children[0];
    Node *body = method->children[method->count - 1];
    assert(body->kind == NK_BODY);
    return body->children[body->count - 1];
}

int main(void) {
    ParseResult expr = parse("method f() begin a := b := -f()[i] + 2 * 3; end;");
    assert(!expr.errors && !expr.out_of_memory);
    Node *assign = block(&expr)->children[0]->children[0];
    assert(!strcmp(assign->text, ":=") && !strcmp(assign->children[1]->text, ":="));
    assert(!strcmp(assign->children[0]->role, "lhs"));
    assert(!strcmp(assign->children[1]->role, "rhs"));
    Node *sum = assign->children[1]->children[1];
    assert(!strcmp(sum->text, "+") && !strcmp(sum->children[1]->text, "*"));
    assert(sum->children[0]->kind == NK_UNARY);
    Node *index = sum->children[0]->children[0];
    assert(index->kind == NK_INDEX && index->children[0]->kind == NK_CALL);
    assert(index->children[1]->kind == NK_INDICES);

    ParseResult branch = parse("method f() begin if a then if b then x(); else y(); end;");
    assert(!branch.errors);
    Node *outer = block(&branch)->children[0];
    assert(outer->count == 2 && outer->children[1]->count == 3);
    assert(!strcmp(outer->children[1]->children[2]->role, "else"));
    free_result(&branch);
    assert(!strcmp(assign->children[0]->text, "a"));
    free_result(&expr);

    ParseResult types = parse("method f(x: array[,,] of array[] of T);");
    assert(!types.errors && types.tree->children[0]->kind == NK_PROTOTYPE);
    Node *args = types.tree->children[0]->children[0];
    Node *array = args->children[0]->children[0];
    assert(!strcmp(array->text, "3") && !strcmp(array->children[0]->text, "1"));
    assert(!strcmp(array->children[0]->children[0]->text, "T"));
    free_result(&types);

    ParseResult lists = parse("method f()\nvar ; : int;\nbegin f()[]; end;");
    assert(!lists.errors);
    Node *vars = lists.tree->children[0]->children[1]->children[0];
    assert(vars->position.column == 0 && block(&lists)->position.column == 0);
    assert(vars->children[0]->count == 0);
    free_result(&lists);

    ParseResult bad = parse("method f() begin\nx := ;\ny := 0b2;\nz := 7; end;");
    assert(bad.errors && bad.errors->position.line == 2 && bad.errors->position.column == 5);
    assert(bad.errors->next && bad.errors->next->position.line == 3);
    assert(block(&bad)->count == 3 && block(&bad)->children[0]->kind == NK_ERROR);
    assert(!strcmp(block(&bad)->children[2]->children[0]->children[0]->text, "z"));
    free_result(&bad);

    ParseResult comments = parse("// header\nmethod f() /* body */ begin print(\"//\"); end;");
    assert(!comments.errors && comments.tree->children[0]->position.line == 2);
    free_result(&comments);

    const char *invalid[] = {"/* unclosed", "def f() end", "method f() begin end",
        "method f() begin a = 1; end;", "method f() begin 'ab'; end;",
        "method f() begin \"unclosed", "method f() begin 0x; end;"};
    for (size_t i = 0; i < sizeof invalid / sizeof *invalid; ++i) {
        ParseResult r = parse(invalid[i]);
        assert(r.errors);
        free_result(&r);
    }
    ParseResult tokens = parse("/* first\nsecond */ method methodical() begin '\xd0\xaf'; x := 0B10; end;");
    assert(!tokens.errors && tokens.tree->children[0]->position.line == 2);
    assert(!strcmp(tokens.tree->children[0]->text, "methodical"));
    assert(block(&tokens)->children[1]->position.column == 41);
    free_result(&tokens);

    ParseResult empty = parse("");
    assert(!empty.errors && empty.tree && !empty.tree->count);
    free_result(&empty);
    return 0;
}
