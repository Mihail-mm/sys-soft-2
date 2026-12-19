#include "lang/tree_writer.h"

static int escaped(FILE *out, const char *text) {
    const char *start = text;
    for (const char *p = text; *p; ++p) {
        unsigned char c = *p;
        if (c >= 32 && c != '"' && c != '\\') continue;
        size_t len = p - start;
        if (fwrite(start, 1, len, out) != len) return 0;
        if (c < 32 && c != '\n' && c != '\r' && c != '\t') {
            if (fprintf(out, "\\u%04x", (unsigned)c) < 0) return 0;
        } else {
            char code = c == '\n' ? 'n' : c == '\r' ? 'r' : c == '\t' ? 't' : c;
            if (fprintf(out, "\\%c", code) < 0) return 0;
        }
        start = p + 1;
    }
    return fputs(start, out) >= 0;
}

static void json_node(FILE *out, const Node *node, int indent) {
    int field = indent + 2;
    fprintf(out, "%*s{\n%*s\"type\": \"%s\"", indent, "", field, "", node_kind_name(node->kind));
    if (node->role) fprintf(out, ",\n%*s\"role\": \"%s\"", field, "", node->role);
    if (*node->text) {
        fprintf(out, ",\n%*s\"value\": \"", field, "");
        escaped(out, node->text);
        fputs("\"", out);
    }
    fprintf(out, ",\n%*s\"line\": %d,\n%*s\"column\": %d",
            field, "", node->position.line, field, "", node->position.column);
    if (node->count) {
        fprintf(out, ",\n%*s\"children\": [\n", field, "");
        for (size_t i = 0; i < node->count; ++i) {
            if (i) fputs(",\n", out);
            json_node(out, node->children[i], field + 2);
        }
        fprintf(out, "\n%*s]", field, "");
    }
    fprintf(out, "\n%*s}", indent, "");
}

int write_json(FILE *out, const Node *root) {
    json_node(out, root, 0);
    return fputs("\n", out) >= 0 && !ferror(out);
}

static int emit(FILE *out, const Node *node, size_t *counter) {
    size_t id = (*counter)++;
    if (fprintf(out, "  n%zu [label=\"%s", id, node_kind_name(node->kind)) < 0) return 0;
    if (*node->text && (fputs("\\n", out) < 0 || !escaped(out, node->text))) return 0;
    if (fprintf(out, "\", tooltip=\"%d:%d\"%s];\n", node->position.line, node->position.column + 1,
                node->count ? "" : ", fillcolor=\"#dbf5e8\"") < 0) return 0;
    for (size_t i = 0; i < node->count; ++i) {
        if (fprintf(out, "  n%zu -> n%zu;\n", id, *counter) < 0 ||
            !emit(out, node->children[i], counter)) return 0;
    }
    return 1;
}

int write_dot(FILE *out, const Node *root) {
    size_t count = 0;
    return fputs("digraph AST {\n  graph [ordering=out];\n"
                 "  node [shape=box, style=\"filled,rounded\", fontname=\"Arial\","
                 " color=\"#476786\", fillcolor=\"#e2efff\"];\n"
                 "  edge [color=\"#476786\"];\n", out) >= 0 &&
           emit(out, root, &count) && fputs("}\n", out) >= 0;
}
