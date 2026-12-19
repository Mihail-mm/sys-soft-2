%option reentrant bison-bridge bison-locations noyywrap nodefault
%option nounput noinput never-interactive nounistd extra-type="Parser *"
%x COMMENT

%{
#include "generated.h"

static void locate(Parser *p, YYLTYPE *loc, const char *text, int len) {
    loc->first_line = p->line;
    loc->first_column = p->column;
    for (int i = 0; i < len; ++i) {
        if (text[i] == '\n') {
            ++p->line;
            p->column = 1;
        } else if (((unsigned char)text[i] & 0xc0) != 0x80) {
            ++p->column;
        }
    }
    loc->last_line = p->line;
    loc->last_column = p->column;
}

#define YY_USER_ACTION locate(yyextra, yylloc, yytext, yyleng); \
    yylval->token = (Token){yytext, (size_t)yyleng};

Parser *yyget_extra(yyscan_t scanner);

static int lexical_error(yyscan_t scanner, YYLTYPE *loc, const char *message) {
    yyerror(loc, yyget_extra(scanner), scanner, message);
    return YYerror;
}
%}

%%
[[:space:]]+                 ;
"//"[^\n]*                   ;
"/*"                         { yyextra->comment = (SourcePosition){yylloc->first_line, yylloc->first_column}; BEGIN(COMMENT); }
<COMMENT>"*/"                BEGIN(INITIAL);
<COMMENT>[^*]+               ;
<COMMENT>"*"                 ;
<COMMENT><<EOF>>             {
    BEGIN(INITIAL);
    yylloc->first_line = yyextra->comment.line;
    yylloc->first_column = yyextra->comment.column;
    return lexical_error(yyscanner, yylloc, "unterminated comment");
}

"method"                     return METHOD;
"begin"                      return BEGIN_BLOCK;
"end"                        return END;
"var"                        return VAR;
"array"                      return ARRAY;
"of"                         return OF;
"if"                         return IF;
"then"                       return THEN;
"else"                       return ELSE;
"while"                      return WHILE;
"do"                         return DO;
"repeat"                     return REPEAT;
"until"                      return UNTIL;
"break"                      return BREAK;
true|false                   return BOOL;
bool|byte|int|uint|long|ulong|char|string  return BUILTIN;
[a-zA-Z_][a-zA-Z_0-9]*       return ID;

0[xX][[:xdigit:]]+           return HEX;
0[xX]                        return lexical_error(yyscanner, yylloc, "expected hexadecimal digit");
0[bB][01]+                   return BITS;
0[bB][0-9]*                  return lexical_error(yyscanner, yylloc, "invalid binary literal");
[0-9]+                       return DEC;
\"([^\"\\]|\\(.|\n))*\"      return STR;
\"([^\"\\]|\\(.|\n))*\\?     return lexical_error(yyscanner, yylloc, "unterminated literal");
\'[^']*\'                    {
    int count = 0;
    for (int i = 1; i < yyleng - 1; ++i)
        if (((unsigned char)yytext[i] & 0xc0) != 0x80) ++count;
    if (count != 1) return lexical_error(yyscanner, yylloc, "expected a single character");
    return CHAR;
}
\'[^']*                      return lexical_error(yyscanner, yylloc, "unterminated literal");

":="                         return ASSIGN;
"||"                         return OR;
"&&"                         return AND;
"=="                         return EQ;
"!="                         return NE;
"<="                         return LE;
">="                         return GE;
"<<"                         return SHL;
">>"                         return SHR;
[][(),:;+*/%&|^~!<>-]        return yytext[0];
.                            return lexical_error(yyscanner, yylloc, "unexpected character");
<<EOF>>                      { locate(yyextra, yylloc, yytext, 0); return YYEOF; }
%%
