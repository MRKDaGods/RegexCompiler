#include "lexer.h"
#include <stdexcept>
#include <iostream>

void lexer_init(LexerContext* ctx, const char* input) {
	ctx->input = input;
	ctx->pos = 0;
	ctx->tokens = std::vector<Token*>();
}

void lexer_run(LexerContext* ctx) {
	while (ctx->input[ctx->pos]) {
		char c = ctx->input[ctx->pos];
		switch (c) {
			case '\n':
			case '\r':
			case '\t':
			case ' ':
				ctx->pos++;
				break;

			case '-':
				ctx->pos++;
				ctx->tokens.push_back(new Token(TokenKind::DASH, "-"));
				break;

			case '.':
				ctx->pos++;
				ctx->tokens.push_back(new Token(TokenKind::DOT, "."));
				break;

			case '+':
				ctx->pos++;
				ctx->tokens.push_back(new Token(TokenKind::PLUS, "+"));
				break;

			case '*':
				ctx->pos++;
				ctx->tokens.push_back(new Token(TokenKind::STAR, "*"));
				break;

			case '?':
				ctx->pos++;
				ctx->tokens.push_back(new Token(TokenKind::QUESTION, "?"));
				break;

			case '(':
				ctx->pos++;
				ctx->tokens.push_back(new Token(TokenKind::OPEN_PAREN, "("));
				continue;

			case ')':
				ctx->pos++;
				ctx->tokens.push_back(new Token(TokenKind::CLOSE_PAREN, ")"));
				continue;

			case '[':
				ctx->pos++;
				ctx->tokens.push_back(new Token(TokenKind::OPEN_BRACKET, "["));
				break;

			case ']':
				ctx->pos++;
				ctx->tokens.push_back(new Token(TokenKind::CLOSE_BRACKET, "]"));
				break;

			case '|':
				ctx->pos++;
				ctx->tokens.push_back(new Token(TokenKind::BAR, "|"));
				break;

			case '^':
				ctx->pos++;
				ctx->tokens.push_back(new Token(TokenKind::CARET, "^"));
				break;

			case '\\':
				ctx->pos++;
				ctx->tokens.push_back(new Token(TokenKind::BACKSLASH, "\\"));
				break;

			default:
				if (isalnum(c)) {
					std::string value(1, c);
					ctx->tokens.push_back(new Token(TokenKind::CHAR, value));
					ctx->pos++;
					continue;
				}

				throw std::runtime_error("Unknown character");
		}
	}

	ctx->tokens.push_back(new Token(TokenKind::END_OF_FILE));
}

void lexer_free(LexerContext* ctx) {
	for (auto& token : ctx->tokens) {
		delete token;
	}

	ctx->tokens.clear();
}

void lexer_print_tokens(const LexerContext* ctx) {
	for (const auto& token : ctx->tokens) {
		switch (token->kind) {
			case TokenKind::DASH:
				std::cout << "DASH ";
				break;

			case TokenKind::DOT:
				std::cout << "DOT ";
				break;

			case TokenKind::PLUS:
				std::cout << "PLUS ";
				break;

			case TokenKind::STAR:
				std::cout << "STAR ";
				break;

			case TokenKind::QUESTION:
				std::cout << "QUESTION ";
				break;

			case TokenKind::OPEN_PAREN:
				std::cout << "OPEN_PAREN ";
				break;

			case TokenKind::CLOSE_PAREN:
				std::cout << "CLOSE_PAREN ";
				break;

			case TokenKind::OPEN_BRACKET:
				std::cout << "OPEN_BRACKET ";
				break;

			case TokenKind::CLOSE_BRACKET:
				std::cout << "CLOSE_BRACKET ";
				break;

			case TokenKind::BAR:
				std::cout << "BAR ";
				break;

			case TokenKind::CARET:
				std::cout << "CARET ";
				break;

			case TokenKind::BACKSLASH:
				std::cout << "BACKSLASH ";
				break;

			case TokenKind::CHAR:
				std::cout << "CHAR(" << token->lexeme << ") ";
				break;
		}
	}

	std::cout << std::endl;
}
