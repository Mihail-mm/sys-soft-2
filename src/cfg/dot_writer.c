#include "cfg/dot_writer.h"
#include "cfg/call_graph.h"
#include <string.h>
#include <stdlib.h>

static void escape(FILE *out, const char *s) {
    const char *start = s;
    for (const char *p = s; *p; ++p) {
        if (*p != '\\' && *p != '"' && *p != '\n' && *p != '\r') continue;
        fwrite(start, 1, (size_t)(p - start), out);
        fprintf(out, "\\%c", *p == '\n' ? 'n' : *p == '\r' ? 'r' : *p);
        start = p + 1;
    }
    fputs(start, out);
}

static void type_name(FILE *out, const Node *type) {
    if (type->kind != NK_ARRAY_TYPE) {
        fputs(type->text, out);
        return;
    }
    fputs("array[", out);
    unsigned long rank = strtoul(type->text, NULL, 10);
    for (unsigned long i = 1; i < rank; ++i) fputs(",", out);
    fputs("] of ", out);
    type_name(out, type->children[0]);
}

static void variables(FILE *out, const Variable *v) {
    for (; v; v = v->next) {
        fputs(v->name, out);
        if (v->type) {
            fputs(": ", out);
            type_name(out, v->type);
        }
        if (v->next) fputs(", ", out);
    }
}

static const char *mnemonic(const Operation *op) {
    static const struct { const char *symbol, *name; } binary[] = {
        {"+", "ADD"}, {"-", "SUB"}, {"*", "MUL"}, {"/", "DIV"}, {"%", "MOD"},
        {"==", "CMP_EQ"}, {"!=", "CMP_NE"}, {"<", "CMP_LT"}, {"<=", "CMP_LE"},
        {">", "CMP_GT"}, {">=", "CMP_GE"}, {"&&", "LOG_AND"}, {"||", "LOG_OR"},
        {"&", "BIT_AND"}, {"|", "BIT_OR"}, {"^", "BIT_XOR"}, {"<<", "SHL"}, {">>", "SHR"}
    };
    switch (op->kind) {
        case OP_ASSIGN: return "ASSIGN";
        case OP_GET: return "GET";
        case OP_VARIABLE: return "IDENT";
        case OP_CALL: return "CALL";
        case OP_INDEX: return "INDEX";
        case OP_BINARY:
            for (size_t i = 0; i < sizeof binary / sizeof *binary; ++i)
                if (!strcmp(op->text, binary[i].symbol)) return binary[i].name;
            break;
        case OP_UNARY:
            switch (*op->text) {
                case '+': return "POS";
                case '-': return "NEG";
                case '!': return "LOG_NOT";
                case '~': return "BIT_NOT";
            }
            break;
        case OP_CONSTANT:
            switch (op->literal) {
                case NK_DEC: return "LITERAL_INT";
                case NK_HEX: return "LITERAL_HEX";
                case NK_BITS: return "LITERAL_BITS";
                case NK_CHAR: return "LITERAL_CHAR";
                case NK_STRING: return "LITERAL_STRING";
                case NK_BOOL: return "LITERAL_BOOL";
                default: break;
            }
    }
    return "INVALID";
}

static void operation(FILE *out, const Operation *op, size_t *serial) {
    size_t id = serial ? (*serial)++ : 0;
    if (serial) fprintf(out, "    op%zu [label=\"", id);
    fputs(mnemonic(op), out);
    if (!op->count) {
        fputs("(", out);
        escape(out, op->text);
        fputs(")", out);
    }
    if (serial) fputs("\"];\n", out);
    else if (op->count) fputs("(", out);
    for (size_t i = 0; i < op->count; ++i) {
        if (serial) {
            const char *guard = "";
            if (i == 1 && op->kind == OP_BINARY) {
                if (!strcmp(op->text, "&&")) guard = " if true";
                if (!strcmp(op->text, "||")) guard = " if false";
            }
            fprintf(out, "    op%zu -> op%zu [label=\"%zu%s\"];\n", id, *serial, i+1, guard);
        } else if (i) fputs(", ", out);
        operation(out, op->operands[i], serial);
    }
    if (!serial && op->count) fputs(")", out);
}

static void tree_block(FILE *out, const BasicBlock *b, size_t *serial) {
    fprintf(out, "  subgraph cluster_%zu {\n    color=\"#93aac0\";\n"
                 "    label=\"Block %zu\";\n    b%zu [label=\"#%zu\", fillcolor=\"#dcf5ea\"];\n",
            b->id, b->id, b->id, b->id);
    size_t order = 1;
    for (Operation *op = b->first; op; op = op->next) {
        fprintf(out, "    b%zu -> op%zu [style=dashed, label=\"%zu. L%d:%d\"];\n",
                b->id, *serial, order++, op->position.line, op->position.column + 1);
        operation(out, op, serial);
    }
    if (b->condition) {
        fprintf(out, "    b%zu -> op%zu [style=dashed, label=\"IF L%d:%d\"];\n",
                b->id, *serial, b->condition->position.line, b->condition->position.column + 1);
        operation(out, b->condition, serial);
    }
    fputs("  }\n", out);
}

static void header(FILE *out) {
    fputs("digraph G {\n"
          "  graph [labelloc=t, fontname=\"Arial\", pad=0.25, nodesep=0.4];\n"
          "  node [shape=box, style=\"filled,rounded\", fillcolor=\"#eff5ff\","
          " color=\"#567392\", fontname=\"Consolas\", fontsize=11, margin=0.14];\n"
          "  edge [fontname=\"Arial\", fontsize=10, color=\"#526985\"];\n", out);
}

bool write_cfg(FILE *out, const Function *fn, bool trees) {
    header(out);
    fprintf(out, "  label=\"method %s(", fn->name);
    variables(out, fn->parameters);
    fputs(")", out);
    if (fn->return_type) {
        fputs(": ", out);
        type_name(out, fn->return_type);
    }
    if (fn->locals) {
        fputs("\\nvar ", out);
        variables(out, fn->locals);
    }
    fputs("\\n", out);
    escape(out, fn->file);
    fprintf(out, ":%d:%d\";\n", fn->position.line, fn->position.column + 1);
    size_t serial = 0;
    if (trees) fputs("  graph [ordering=out];\n", out);
    for (BasicBlock *b = fn->cfg.entry; b; b = b->list_next) {
        if (trees && b != fn->cfg.entry && b != fn->cfg.exit) {
            tree_block(out, b, &serial);
        } else {
            fprintf(out, "  b%zu [", b->id);
            if (b == fn->cfg.entry || b == fn->cfg.exit) {
                fprintf(out, "shape=oval, fillcolor=\"#dcf5ea\", label=\"%s\"",
                        b == fn->cfg.entry ? "entry" : "exit");
            } else {
                if (b->condition) fputs("fillcolor=\"#fff0c9\", ", out);
                fprintf(out, "label=\"#%zu\\l", b->id);
                for (Operation *op = b->first; op; op = op->next) {
                    fprintf(out, "L%d:%d  ", op->position.line, op->position.column + 1);
                    operation(out, op, NULL);
                    fputs("\\l", out);
                }
                if (b->condition) {
                    fprintf(out, "L%d:%d  IF ", b->condition->position.line, b->condition->position.column + 1);
                    operation(out, b->condition, NULL);
                    fputs("\\l", out);
                }
                fputs("\"", out);
            }
            fputs("];\n", out);
        }
        if (b->next) fprintf(out, "  b%zu -> b%zu;\n", b->id, b->next->id);
        if (b->condition) {
            fprintf(out, "  b%zu -> b%zu [label=\"true\", color=\"#13815c\"];\n", b->id, b->on_true->id);
            fprintf(out, "  b%zu -> b%zu [label=\"false\", color=\"#c64b37\"];\n", b->id, b->on_false->id);
        }
    }
    return fputs("}\n", out) >= 0 && !ferror(out);
}

bool write_call_graph(FILE *out, const Analysis *a) {
    header(out);
    fputs("  rankdir=LR;\n  label=\"Call graph\";\n", out);
    for (const Function *fn = a->functions; fn; fn = fn->next) {
        fprintf(out, "  \"%s\" [label=\"%s\\n", fn->name, fn->name);
        escape(out, fn->file);
        fprintf(out, ":%d\"%s];\n", fn->position.line, fn->body ? "" : ", style=dashed");
    }
    for (const CallEdge *edge = a->calls; edge; edge = edge->next) {
        if (!edge->callee)
            fprintf(out, "  \"%s\" [style=dashed, shape=%s];\n", edge->name,
                    !strcmp(edge->name, "<indirect>") ? "diamond" : "box");
        fprintf(out, "  \"%s\" -> \"%s\" [label=\"%zu\", tooltip=\"",
                edge->caller->name, edge->name, edge->count);
        for (CallSite *s = edge->sites; s; s = s->next)
            fprintf(out, "%d:%d%s", s->position.line, s->position.column + 1, s->next ? ", " : "");
        fputs("\"];\n", out);
    }
    return fputs("}\n", out) >= 0 && !ferror(out);
}
