#pragma once

#include "ast.h"
#include "lexer.h"

struct ParserContext {
	LexerContext* lexerCtx;
	size_t pos;
	AST* ast;
};

void parser_init(ParserContext* ctx, LexerContext* lexerCtx);
void parser_run(ParserContext* ctx);
void parser_free(ParserContext* ctx);

const char* parser_charset();