#include "cfg/dot_writer.h"
#include "lang/parser.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <direct.h>
#endif

static char *read_source(const char *path) {
    FILE *file = fopen(path, "rb");
    if (!file) return NULL;
    long size = -1;
    if (fseek(file, 0, SEEK_END) == 0) size = ftell(file);
    char *text = NULL;
    if (size >= 0 && fseek(file, 0, SEEK_SET) == 0) text = malloc((size_t)size + 1);
    int ok = text && fread(text, 1, (size_t)size, file) == (size_t)size;
    if (fclose(file) != 0 || !ok || memchr(text, 0, (size_t)size)) {
        free(text);
        return NULL;
    }
    text[size] = '\0';
    return text;
}

static bool make_dirs(char *dir) {
    char *end = dir + strlen(dir);
    for (char *p = dir; p <= end; ++p) {
        if (*p && *p != '/' && *p != '\\') continue;
        char saved = *p;
        *p = '\0';
        if (p != dir && p[-1] != ':') {
#ifdef _WIN32
            int rc = _mkdir(dir);
#else
            int rc = mkdir(dir, 0777);
#endif
            if (rc && errno != EEXIST) {
                perror(dir);
                *p = saved;
                return false;
            }
        }
        *p = saved;
        if (!saved) break;
    }
    return true;
}

static char *output_path(const char *dir, const char *source, const char *method) {
    const char *base = source;
    for (const char *p = source; *p; ++p)
        if (*p == '/' || *p == '\\') base = p + 1;
    const char *ext = strrchr(base, '.');
    size_t stem = ext && ext != base ? (size_t)(ext - base) : strlen(base);
    size_t prefix = dir ? strlen(dir) + 1 : (size_t)(base - source);
    size_t tail = method ? stem + strlen(method) + sizeof "..dot" : sizeof "callgraph.dot";
    char *path = malloc(prefix + tail);
    if (!path) return NULL;
    if (dir) snprintf(path, prefix + 1, "%s/", dir);
    else memcpy(path, source, prefix);
    if (method) {
        memcpy(path + prefix, base, stem);
        snprintf(path + prefix + stem, tail - stem, ".%s.dot", method);
    } else strcpy(path + prefix, "callgraph.dot");
    return path;
}

static bool save(char *path, const Function *fn, const Analysis *a, bool expanded) {
    if (!path) {
        fprintf(stderr, "Out of memory\n");
        return false;
    }
    FILE *out = fopen(path, "wb");
    bool ok = out && (fn ? write_cfg(out, fn, expanded) : write_call_graph(out, a));
    if (out && fclose(out)) ok = false;
    if (ok) printf("Written %s\n", path);
    else fprintf(stderr, "%s: cannot write graph\n", path);
    free(path);
    return ok;
}

static bool run(SourceFile *files, size_t count, bool expanded, char *dir) {
    Analysis a = analyze(files, count);
    for (Issue *e = a.issues; e; e = e->next)
        fprintf(stderr, "%s:%d:%d: %s: %s%s%s\n", e->file, e->position.line,
                e->position.column + 1, e->warning ? "warning" : "error",
                e->message, e->name ? " " : "", e->name ? e->name : "");
    if (a.out_of_memory) fprintf(stderr, "Out of memory\n");
    bool ok = !a.failed && (!dir || make_dirs(dir));
    if (ok) {
        const char *main_file = NULL;
        for (Function *fn = a.functions; fn; fn = fn->next) {
            if (!fn->body) continue;
            if (!strcmp(fn->name, "main")) main_file = fn->file;
            if (!save(output_path(dir, fn->file, fn->name), fn, &a, expanded)) ok = false;
        }
        if (!main_file && !dir)
            fprintf(stderr, "warning: no main, placing callgraph next to %s\n", files[0].name);
        if (!save(output_path(dir, main_file ? main_file : files[0].name, NULL), NULL, &a, false)) ok = false;
    }
    free_analysis(&a);
    return ok;
}

int main(int argc, char **argv) {
    bool expanded = false;
    char *dir = NULL;
    size_t count = 0;
    for (int i = 1; i < argc; ++i) {
        if (!strcmp(argv[i], "-o") || !strcmp(argv[i], "--output")) {
            if (dir || ++i == argc || !*argv[i]) goto usage;
            dir = argv[i];
        } else if (!strcmp(argv[i], "--trees")) {
            expanded = true;
        } else if (argv[i][0] == '-') goto usage;
        else argv[++count] = argv[i];
    }
    if (!count) goto usage;

    SourceFile *files = calloc(count, sizeof *files);
    ParseResult *trees = calloc(count, sizeof *trees);
    bool ok = files && trees;
    if (!ok) fprintf(stderr, "Out of memory\n");
    for (size_t i = 0; files && trees && i < count; ++i) {
        const char *name = argv[i + 1];
        char *source = read_source(name);
        if (!source) {
            fprintf(stderr, "%s: cannot read text file\n", name);
            ok = false;
            continue;
        }
        trees[i] = parse(source);
        free(source);
        files[i] = (SourceFile){name, trees[i].tree};
        for (Diagnostic *e = trees[i].errors; e; e = e->next)
            fprintf(stderr, "%s:%d:%d: %s\n", name, e->position.line, e->position.column + 1, e->message);
        if (trees[i].out_of_memory) fprintf(stderr, "%s: out of memory\n", name);
        if (trees[i].errors || trees[i].out_of_memory || !trees[i].tree) ok = false;
    }
    if (ok) ok = run(files, count, expanded, dir);
    if (trees) for (size_t i = 0; i < count; ++i) free_result(&trees[i]);
    free(trees);
    free(files);
    return ok ? EXIT_SUCCESS : EXIT_FAILURE;

usage:
    fprintf(stderr, "Usage: lab2 [-o directory] [--trees] input.txt [input.txt ...]\n");
    return EXIT_FAILURE;
}

