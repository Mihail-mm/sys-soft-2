#include "generated.h"
#include "scanner.h"
#include <limits.h>
#include <stdlib.h>
#include <string.h>

void yyerror(YYLTYPE *loc, Parser *p, void *scanner, const char *message) {
    (void)scanner;
    Diagnostic *error = malloc(sizeof(Diagnostic) + strlen(message) + 1);
    if (!error) {
        p->result.out_of_memory = 1;
        return;
    }
    *error = (Diagnostic){.position = {loc->first_line, loc->first_column - 1}};
    strcpy(error->message, message);
    if (p->last_error) p->last_error->next = error;
    else p->result.errors = error;
    p->last_error = error;
}

ParseResult parse(const char *source) {
    Parser parser = {.line = 1, .column = 1};
    yyscan_t scanner;
    size_t size = strlen(source);
    if (size > INT_MAX - 2 || yylex_init_extra(&parser, &scanner))
        return (ParseResult){.out_of_memory = 1};
    YY_BUFFER_STATE buffer = yy_scan_bytes(source, (int)size, scanner);
    if (yyparse(&parser, scanner) == 2) parser.result.out_of_memory = 1;
    yy_delete_buffer(buffer, scanner);
    yylex_destroy(scanner);
    return parser.result;
}
