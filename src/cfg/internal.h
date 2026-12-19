#pragma once

#include "cfg/cfg.h"

void *allocate(Analysis *a, size_t size);
void report(Analysis *a, const char *file, SourcePosition pos, bool warning,
            const char *message, const char *name);
Function *find_function(Analysis *a, const char *name);
Operation *lower(Analysis *a, const Function *fn, const Node *node);
void build_cfg(Analysis *a, Function *fn);
void build_calls(Analysis *a);
