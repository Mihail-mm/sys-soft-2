#pragma once

#include "cfg/cfg.h"

typedef struct CallSite {
    SourcePosition position;
    struct CallSite *next;
} CallSite;

typedef struct CallEdge {
    const Function *caller, *callee;
    const char *name;
    CallSite *sites;
    size_t count;
    struct CallEdge *next;
} CallEdge;
