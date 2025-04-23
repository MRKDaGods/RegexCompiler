#include "parser.h"

#include <stdexcept>

// Grammar:
// regex    → union
// union    → concat ( "|" concat )*
// concat   → repeat+
// repeat   → primary ( "*" | "+" | "?" )?
// primary  → character | "(" regex ")" | "[" charClass "]"
// charClass→ ( character ( "-" character? )? )+
// character→ any character except metacharacters, or escaped metacharacter

Expr* parser_regex(ParserContext* ctx);
Expr* parser_union(ParserContext* ctx);
Expr* parser_concat(ParserContext* ctx);
Expr* parser_repeat(ParserContext* ctx);
Expr* parser_primary(ParserContext* ctx);
Expr* parser_char_class(ParserContext* ctx);
Expr* parser_character(ParserContext* ctx);
Expr* parser_wildcard(ParserContext* ctx);
Expr* parser_escapeseq(ParserContext* ctx);

bool parser_check(ParserContext* ctx, TokenKind kind);

void parser_init(ParserContext* ctx, LexerContext* lexerCtx) {
	ctx->lexerCtx = lexerCtx;
	ctx->pos = 0;
	ctx->ast = nullptr;
}

void parser_run(ParserContext* ctx) {
	if (ctx->lexerCtx->tokens.empty()) {
		throw std::runtime_error("No tokens to parse");
	}

	auto root = parser_regex(ctx);
	ctx->ast = new AST(root);

	if (!parser_check(ctx, TokenKind::END_OF_FILE)) {
		throw std::runtime_error("Unexpected tokens at end of input");
	}
}

void parser_free(ParserContext* ctx) {
	if (ctx->ast) {
		delete ctx->ast;
		ctx->ast = nullptr;
	}

	ctx->pos = 0;
	ctx->lexerCtx = nullptr;
}

const char* parser_charset() {
	static const char charset[] = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789[]()|^\\+*?-";
	return charset;
}

bool parser_check(ParserContext* ctx, TokenKind kind) {
	return ctx->lexerCtx->tokens[ctx->pos]->kind == kind;
}

Token* parser_current(ParserContext* ctx) {
	return ctx->lexerCtx->tokens[ctx->pos];
}

void parser_advance(ParserContext* ctx) {
	if (ctx->pos < ctx->lexerCtx->tokens.size()) {
		ctx->pos++;
	}
}

bool parser_match(ParserContext* ctx, TokenKind kind) {
	if (parser_check(ctx, kind)) {
		ctx->pos++;
		return true;
	}

	return false;
}

void parser_consume(ParserContext* ctx, TokenKind kind, const std::string& msg) {
	if (!parser_match(ctx, kind)) {
		throw std::runtime_error(msg);
	}
}

Expr* parser_regex(ParserContext* ctx) {
	return parser_union(ctx);
}

Expr* parser_union(ParserContext* ctx) {
	Expr* expr = parser_concat(ctx);

	while (parser_match(ctx, TokenKind::BAR)) {
		Token* token = ctx->lexerCtx->tokens[ctx->pos - 1];
		Expr* right = parser_concat(ctx);
		expr = new UnionExpr(token, expr, right);
	}

	return expr;
}

Expr* parser_concat(ParserContext* ctx) {
	Expr* expr = parser_repeat(ctx);

	while (!parser_check(ctx, TokenKind::BAR) &&
		!parser_check(ctx, TokenKind::CLOSE_PAREN) &&
		!parser_check(ctx, TokenKind::END_OF_FILE)) {
		Token* token = parser_current(ctx);
		Expr* right = parser_repeat(ctx);
		expr = new ConcatExpr(token, expr, right);
	}

	return expr;
}

// * + ?
Expr* parser_repeat(ParserContext* ctx) {
	Expr* expr = parser_primary(ctx);

	if (parser_match(ctx, TokenKind::STAR)) {
		Token* token = ctx->lexerCtx->tokens[ctx->pos - 1];
		return new StarExpr(token, expr);
	}

	if (parser_match(ctx, TokenKind::PLUS)) {
		Token* token = ctx->lexerCtx->tokens[ctx->pos - 1];
		return new PlusExpr(token, expr);
	}

	if (parser_match(ctx, TokenKind::QUESTION)) {
		Token* token = ctx->lexerCtx->tokens[ctx->pos - 1];
		return new QuestionExpr(token, expr);
	}

	return expr;
}

Expr* parser_primary(ParserContext* ctx) {
	if (parser_match(ctx, TokenKind::OPEN_PAREN)) {
		Token* token = parser_current(ctx);
		Expr* expr = parser_regex(ctx);
		parser_consume(ctx, TokenKind::CLOSE_PAREN, "Expected ')' after expression");
		return new GroupExpr(token, expr);
	}

	if (parser_check(ctx, TokenKind::OPEN_BRACKET)) {
		return parser_char_class(ctx);
	}

	if (parser_check(ctx, TokenKind::CHAR) || parser_check(ctx, TokenKind::DASH)) {
		return parser_character(ctx);
	}

	if (parser_check(ctx, TokenKind::DOT)) {
		return parser_wildcard(ctx);
	}

	if (parser_match(ctx, TokenKind::BACKSLASH)) {
		return parser_escapeseq(ctx);
	}

	throw std::runtime_error("Expected expression");
}

bool parser_char_class_is_allowed(ParserContext* ctx) {
	Token* token = parser_current(ctx);

	// All chars are allowed except [ ] EOF
	switch (token->kind) {
		case TokenKind::CLOSE_BRACKET: // Must be escaped
		case TokenKind::END_OF_FILE:
			return false;
		default:
			return true;
	}
}

Expr* parser_char_class(ParserContext* ctx) {
	Token* token = parser_current(ctx);
	parser_consume(ctx, TokenKind::OPEN_BRACKET, "Expected '[' at the start of character class");

	std::vector<Expr*> chars;
	bool negate = false;

	while (!parser_check(ctx, TokenKind::CLOSE_BRACKET) &&
		!parser_check(ctx, TokenKind::END_OF_FILE)) {

		if (parser_char_class_is_allowed(ctx)) {
			Expr* start = parser_character(ctx); // Always returns CharExpr, so check lexeme for \ and ^

			// Check for range expression like a-z
			if (parser_match(ctx, TokenKind::DASH)) {
				if (parser_check(ctx, TokenKind::CHAR)) {
					Expr* end = parser_character(ctx);

					// Check if end is a valid character
					if (end->token->lexeme[0] < start->token->lexeme[0]) {
						throw std::runtime_error("Invalid range in character class");
					}

					chars.push_back(new RangeExpr(token, start, end));
				}
				else {
					// Add start & dash
					chars.push_back(start);
					chars.push_back(new CharExpr(token, '-'));
				}
			}
			else if (start->token->lexeme == "^") { // Since start is a CharExpr, we can check lexeme
				if (!negate && chars.empty()) {
					// Negate the character class
					negate = true;
				}
				else {
					chars.push_back(new CharExpr(token, '^'));
				}
			}
			else if (start->token->lexeme == "\\") {
				// Escape sequence
				chars.push_back(parser_escapeseq(ctx));
			}
			else {
				chars.push_back(start);
			}
		}
		else {
			throw std::runtime_error("Expected character in character class");
		}
	}

	parser_consume(ctx, TokenKind::CLOSE_BRACKET, "Expected ']' at the end of character class");

	return new CharClassExpr(token, chars, negate);
}

Expr* parser_character(ParserContext* ctx) {
	Token* token = parser_current(ctx);
	parser_advance(ctx);
	return new CharExpr(token, token->lexeme[0]);
}

Expr* parser_wildcard(ParserContext* ctx) {
	Token* token = parser_current(ctx);
	parser_advance(ctx);

	std::vector<Expr*> chars;

	for (auto* c = parser_charset(); *c; c++) {
		chars.push_back(new CharExpr(token, *c));
	}

	return new CharClassExpr(token, chars, false);
}

Expr* parser_escapeseq(ParserContext* ctx) {
	// Escape all except characters
	Token* token = parser_current(ctx);
	if (parser_check(ctx, TokenKind::CHAR)) {
		throw std::runtime_error("Invalid escape sequence");
	}

	// Literally anything else
	return parser_character(ctx);
}