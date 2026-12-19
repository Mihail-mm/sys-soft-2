#pragma once

#include "lang/ast.h"
#include <stdio.h>

int write_json(FILE *out, const Node *root);
int write_dot(FILE *out, const Node *root);
