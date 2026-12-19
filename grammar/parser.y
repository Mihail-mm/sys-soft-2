%define api.pure full
%define parse.error detailed
%define parse.lac full
%locations
%parse-param {Parser *p}
%param {void *scanner}

%code requires {
#include "ast_builder.h"
}

%code provides {
int yylex(YYSTYPE *value, YYLTYPE *loc, void *scanner);
void yyerror(YYLTYPE *loc, Parser *p, void *scanner, const char *message);
}

%code {
#include <stdio.h>

#define POS(loc) ((SourcePosition){(loc).first_line, (loc).first_column - 1})
#define NODE(kind, loc) make_node(p, kind, POS(loc), (Token){0})
#define LEAF(kind, loc, text) make_node(p, kind, POS(loc), text)
#define add(parent, child) attach(p, parent, child, NULL)
}

%union {
    Token token;
    Node *node;
    size_t rank;
}

%token METHOD "method" VAR "var" BEGIN_BLOCK "begin" END "end" ARRAY "array" OF "of"
%token IF "if" THEN "then" ELSE "else" DO "do" REPEAT "repeat"
%token BREAK "break"
%token <token> WHILE "while" UNTIL "until"
%type <token> repeat_kind
%token <token> ID "identifier" BUILTIN "type" BOOL "boolean" STR "string"
%token <token> CHAR "character" HEX "hex" BITS "bits" DEC "decimal"
%token <token> ASSIGN ":=" OR "||" AND "&&" EQ "==" NE "!=" LE "<=" GE ">=" SHL "<<" SHR ">>"
%token <token> '+' '-' '*' '/' '%' '|' '&' '^' '!' '~' '<' '>'
%type <node> source method signature args params param annotation type body variables decls names
%type <node> block statements statement expr primary list expressions
%type <rank> rank

%precedence THEN
%precedence ELSE
%right ASSIGN
%left OR
%left AND
%left '|'
%left '^'
%left '&'
%left EQ NE
%left '<' LE '>' GE
%left SHL SHR
%left '+' '-'
%left '*' '/' '%'
%precedence UNARY

%%
source:
    %empty                  { $$ = p->result.tree = NODE(NK_SOURCE, @$); }
  | source method           { $$ = add($1, $2); }
  | source error ';'        { $$ = add($1, NODE(NK_ERROR, @2)); yyerrok; }
;

method:
    signature ';'           { $$ = $1; if ($$) $$->kind = NK_PROTOTYPE; }
  | signature body          { $$ = add($1, $2); }
;

signature:
    METHOD ID '(' args ')' annotation {
        $$ = add(LEAF(NK_FUNC_DEF, @1, $2), $4);
        if ($6) {
            Node *ret = make_node(p, NK_RETURN_TYPE, $6->position, (Token){0});
            add($$, add(ret, $6));
        }
    }
;

args:
    %empty                  { $$ = NODE(NK_ARGS, @$); }
  | params
;

params:
    param                   { $$ = add(NODE(NK_ARGS, @1), $1); }
  | params ',' param        { $$ = add($1, $3); }
;

param:
    ID annotation           { $$ = attach(p, LEAF(NK_ARG, @1, $1), $2, "type"); }
;

annotation:
    %empty                  { $$ = NULL; }
  | ':' type                { $$ = $2; }
;

type:
    BUILTIN                 { $$ = LEAF(NK_BUILTIN_TYPE, @1, $1); }
  | ID                      { $$ = LEAF(NK_CUSTOM_TYPE, @1, $1); }
  | ARRAY '[' rank ']' OF type {
        char digits[sizeof(size_t) * 3 + 1];
        int len = snprintf(digits, sizeof digits, "%zu", $3);
        Token rank = {digits, (size_t)len};
        $$ = attach(p, LEAF(NK_ARRAY_TYPE, @1, rank), $6, "element");
    }
;

rank:
    %empty                  { $$ = 1; }
  | rank ','                { $$ = $1 + 1; }
;

body:
    variables block         { $$ = add(add(NODE(NK_BODY, @2), $1), $2); }
;

variables:
    %empty                  { $$ = NULL; }
  | decls
;

decls:
    VAR                     { $$ = NODE(NK_VARIABLES, @1); }
  | decls annotation ';'    { $$ = add($1, attach(p, NODE(NK_DECLARATION, @2), $2, "type")); }
  | decls names annotation ';' { $$ = add($1, attach(p, $2, $3, "type")); }
  | decls error ';'         { $$ = add($1, NODE(NK_ERROR, @2)); yyerrok; }
;

names:
    ID                      { $$ = add(NODE(NK_DECLARATION, @1), LEAF(NK_NAME, @1, $1)); }
  | names ',' ID            { $$ = add($1, LEAF(NK_NAME, @3, $3)); }
;

block:
    statements END ';'      { $$ = $1; }
;

statements:
    BEGIN_BLOCK             { $$ = NODE(NK_BLOCK, @1); }
  | statements statement    { $$ = add($1, $2); }
  | statements error ';'    { $$ = add($1, NODE(NK_ERROR, @2)); yyerrok; }
;

statement:
    block
  | IF expr THEN statement %prec THEN {
        $$ = attach(p, NODE(NK_IF, @1), $2, "cond");
        attach(p, $$, $4, "then");
    }
  | IF expr THEN statement ELSE statement {
        $$ = attach(p, NODE(NK_IF, @1), $2, "cond");
        attach(p, $$, $4, "then");
        attach(p, $$, $6, "else");
    }
  | WHILE expr DO statement {
        $$ = attach(p, LEAF(NK_LOOP, @1, $1), $2, "cond");
        attach(p, $$, $4, "body");
    }
  | REPEAT statement repeat_kind expr ';' {
        $$ = attach(p, LEAF(NK_REPEAT, @1, $3), $2, "body");
        attach(p, $$, $4, "cond");
    }
  | BREAK ';'               { $$ = NODE(NK_BREAK, @1); }
  | expr ';'                { $$ = add(NODE(NK_EXPR_STATEMENT, @1), $1); }
;

repeat_kind:
    WHILE
  | UNTIL
;

expr:
    primary
  | expr ASSIGN expr        { $$ = binary(p, POS(@2), $2, $1, $3); }
  | expr OR     expr        { $$ = binary(p, POS(@2), $2, $1, $3); }
  | expr AND    expr        { $$ = binary(p, POS(@2), $2, $1, $3); }
  | expr '|'    expr        { $$ = binary(p, POS(@2), $2, $1, $3); }
  | expr '^'    expr        { $$ = binary(p, POS(@2), $2, $1, $3); }
  | expr '&'    expr        { $$ = binary(p, POS(@2), $2, $1, $3); }
  | expr EQ     expr        { $$ = binary(p, POS(@2), $2, $1, $3); }
  | expr NE     expr        { $$ = binary(p, POS(@2), $2, $1, $3); }
  | expr '<'    expr        { $$ = binary(p, POS(@2), $2, $1, $3); }
  | expr LE     expr        { $$ = binary(p, POS(@2), $2, $1, $3); }
  | expr '>'    expr        { $$ = binary(p, POS(@2), $2, $1, $3); }
  | expr GE     expr        { $$ = binary(p, POS(@2), $2, $1, $3); }
  | expr SHL    expr        { $$ = binary(p, POS(@2), $2, $1, $3); }
  | expr SHR    expr        { $$ = binary(p, POS(@2), $2, $1, $3); }
  | expr '+'    expr        { $$ = binary(p, POS(@2), $2, $1, $3); }
  | expr '-'    expr        { $$ = binary(p, POS(@2), $2, $1, $3); }
  | expr '*'    expr        { $$ = binary(p, POS(@2), $2, $1, $3); }
  | expr '/'    expr        { $$ = binary(p, POS(@2), $2, $1, $3); }
  | expr '%'    expr        { $$ = binary(p, POS(@2), $2, $1, $3); }
  | '+' expr %prec UNARY    { $$ = add(LEAF(NK_UNARY, @1, $1), $2); }
  | '-' expr %prec UNARY    { $$ = add(LEAF(NK_UNARY, @1, $1), $2); }
  | '!' expr %prec UNARY    { $$ = add(LEAF(NK_UNARY, @1, $1), $2); }
  | '~' expr %prec UNARY    { $$ = add(LEAF(NK_UNARY, @1, $1), $2); }
;

primary:
    ID                      { $$ = LEAF(NK_PLACE, @1, $1); }
  | BOOL                    { $$ = LEAF(NK_BOOL, @1, $1); }
  | STR                     { $$ = LEAF(NK_STRING, @1, $1); }
  | CHAR                    { $$ = LEAF(NK_CHAR, @1, $1); }
  | HEX                     { $$ = LEAF(NK_HEX, @1, $1); }
  | BITS                    { $$ = LEAF(NK_BITS, @1, $1); }
  | DEC                     { $$ = LEAF(NK_DEC, @1, $1); }
  | '(' expr ')'            { $$ = add(NODE(NK_BRACES, @1), $2); }
  | primary '(' list ')'    { $$ = add(attach(p, NODE(NK_CALL, @1), $1, "callee"), $3); }
  | primary '[' list ']'    {
        if ($3) $3->kind = NK_INDICES;
        $$ = add(attach(p, NODE(NK_INDEX, @1), $1, "target"), $3);
    }
;

list:
    %empty                  { $$ = NODE(NK_CALL_ARGS, @$); }
  | expressions
;

expressions:
    expr                    { $$ = add(NODE(NK_CALL_ARGS, @1), $1); }
  | expressions ',' expr    { $$ = add($1, $3); }
;
%%
