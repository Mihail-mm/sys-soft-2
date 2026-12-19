#pragma once

#include "cfg/cfg.h"
#include <stdio.h>

bool write_cfg(FILE *out, const Function *function, bool trees);
bool write_call_graph(FILE *out, const Analysis *analysis);
