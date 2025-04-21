#pragma once

#include "token.h"

#include <string>
#include <vector>

struct LexerContext {
	const char* input;
	size_t pos;
	std::vector<Token*> tokens;
};

void lexer_init(LexerContext* ctx, const char* input);
void lexer_run(LexerContext* ctx);
void lexer_free(LexerContext* ctx);
void lexer_print_tokens(const LexerContext* ctx);