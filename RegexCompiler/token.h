#pragma once

#include <string>

enum class TokenKind {
	DASH,
	DOT,
	PLUS,
	STAR,
	QUESTION,
	OPEN_PAREN,
	CLOSE_PAREN,
	OPEN_BRACKET,
	CLOSE_BRACKET,
	BAR,
	CARET,
	BACKSLASH,
	CHAR,

	END_OF_FILE
};

struct Token {
	TokenKind kind;
	std::string lexeme;

	Token(TokenKind kind, const std::string& lexeme = "") : kind(kind), lexeme(lexeme) {}
};