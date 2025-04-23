#include "optimizer.h"

#include <memory>
#include <unordered_map>
#include <optional>
#include <set>

class RegexOptimizer : public ASTVisitor {
private:
	std::unordered_map<const Expr*, Expr*> optimizedExprs;

	Token* cloneToken(Token* token) {
		return new Token(token->kind, token->lexeme);
	}

	bool tryOptimizeRepeatedCharUnion(const UnionExpr* expr, Expr* left, Expr* right) {
		// Extract character and repetition information from expressions
		struct CharInfo {
			char character;
			bool hasPlus = false;      // a+
			bool hasStar = false;      // a*
			bool hasQuestion = false;  // a?
			int repeatCount = 0;       // aa, aaa, etc.
		};

		auto getCharInfo = [this](Expr* expr) -> std::optional<CharInfo> {
			// Handle direct character
			if (auto* charExpr = dynamic_cast<CharExpr*>(expr)) {
				return CharInfo{ charExpr->value, false, false, false, 1 };
			}

			// Handle concatenation of same character (aa, aaa, etc)
			if (auto* concatExpr = dynamic_cast<ConcatExpr*>(expr)) {
				std::vector<char> chars;
				if (!extractConcatenatedChars(concatExpr, chars)) {
					return std::nullopt;
				}

				// Check if all chars are the same
				if (chars.empty()) return std::nullopt;

				char firstChar = chars[0];
				for (char c : chars) {
					if (c != firstChar) return std::nullopt;
				}

				return CharInfo{ firstChar, false, false, false, static_cast<int>(chars.size()) };
			}

			// Handle a+
			if (auto* plusExpr = dynamic_cast<PlusExpr*>(expr)) {
				if (auto* charExpr = dynamic_cast<CharExpr*>(plusExpr->expr)) {
					return CharInfo{ charExpr->value, true, false, false, 0 };
				}
			}

			// Handle a*
			if (auto* starExpr = dynamic_cast<StarExpr*>(expr)) {
				if (auto* charExpr = dynamic_cast<CharExpr*>(starExpr->expr)) {
					return CharInfo{ charExpr->value, false, true, false, 0 };
				}
			}

			// Handle a?
			if (auto* questionExpr = dynamic_cast<QuestionExpr*>(expr)) {
				if (auto* charExpr = dynamic_cast<CharExpr*>(questionExpr->expr)) {
					return CharInfo{ charExpr->value, false, false, true, 0 };
				}
			}

			return std::nullopt;
		};

		auto leftInfo = getCharInfo(left);
		auto rightInfo = getCharInfo(right);

		// If both sides contain the same character with different repetition patterns
		if (leftInfo && rightInfo && leftInfo->character == rightInfo->character) {
			char ch = leftInfo->character;
			bool hasPlus = leftInfo->hasPlus || rightInfo->hasPlus;
			bool hasStar = leftInfo->hasStar || rightInfo->hasStar;

			// a+ has higher precedence than a*
			if (hasPlus) {
				auto* charExpr = new CharExpr(cloneToken(expr->token), ch);
				optimizedExprs[expr] = new PlusExpr(cloneToken(expr->token), charExpr);
				return true;
			}

			// Use a* unless repeatCount > 0, then use a+
			if (hasStar) {
				if (leftInfo->repeatCount > 0 || rightInfo->repeatCount > 0) {
					auto* charExpr = new CharExpr(cloneToken(expr->token), ch);
					optimizedExprs[expr] = new PlusExpr(cloneToken(expr->token), charExpr);
					return true;
				}
				else {
					auto* charExpr = new CharExpr(cloneToken(expr->token), ch);
					optimizedExprs[expr] = new StarExpr(cloneToken(expr->token), charExpr);
					return true;
				}
			}

			// If we have repeated characters (aa|aaa), convert to a+
			if (leftInfo->repeatCount > 1 || rightInfo->repeatCount > 1) {
				auto* charExpr = new CharExpr(cloneToken(expr->token), ch);
				optimizedExprs[expr] = new PlusExpr(cloneToken(expr->token), charExpr);
				return true;
			}

			// Handle (a|aa) -> a+
			if ((leftInfo->repeatCount == 1 && rightInfo->repeatCount > 0) ||
				(rightInfo->repeatCount == 1 && leftInfo->repeatCount > 0)) {
				auto* charExpr = new CharExpr(cloneToken(expr->token), ch);
				optimizedExprs[expr] = new PlusExpr(cloneToken(expr->token), charExpr);
				return true;
			}
		}

		return false;
	}

	bool extractConcatenatedChars(const ConcatExpr* expr, std::vector<char>& chars) {
		if (auto* leftChar = dynamic_cast<CharExpr*>(expr->left)) {
			chars.push_back(leftChar->value);
		}
		else if (auto* leftConcat = dynamic_cast<ConcatExpr*>(expr->left)) {
			if (!extractConcatenatedChars(leftConcat, chars)) {
				return false;
			}
		}
		else {
			return false;  // Not a character or concat
		}

		if (auto* rightChar = dynamic_cast<CharExpr*>(expr->right)) {
			chars.push_back(rightChar->value);
		}
		else if (auto* rightConcat = dynamic_cast<ConcatExpr*>(expr->right)) {
			if (!extractConcatenatedChars(rightConcat, chars)) {
				return false;
			}
		}
		else {
			return false;  // Not a character or concat
		}

		return true;
	}

public:
	AST* optimize(const AST* ast) {
		if (!ast || !ast->root) {
			return nullptr;
		}

		ast->root->accept(this);

		auto* optimizedRoot = optimizedExprs[ast->root];
		if (optimizedRoot) {
			return new AST(optimizedRoot);
		}

		return nullptr;
	}

	Expr* getOptimized(const Expr* expr) {
		auto it = optimizedExprs.find(expr);
		return (it != optimizedExprs.end()) ? it->second : nullptr;
	}

	void visit(const CharExpr* expr) override {
		optimizedExprs[expr] = new CharExpr(cloneToken(expr->token), expr->value);
	}

	void visit(const GroupExpr* expr) override { // ([a-z]) -> [a-z] or ([a-z])* -> [a-z]* or (a)* -> a*
		expr->expr->accept(this);
		auto* optimizedInner = getOptimized(expr->expr);

		if (!optimizedInner) return;

		// Eliminate unnecessary grouping
		if (dynamic_cast<CharExpr*>(optimizedInner) ||
			dynamic_cast<CharClassExpr*>(optimizedInner) ||
			dynamic_cast<StarExpr*>(optimizedInner) ||  // (a*) -> a*
			dynamic_cast<PlusExpr*>(optimizedInner) ||  // (a+) -> a+
			dynamic_cast<QuestionExpr*>(optimizedInner)) {  // (a?) -> a?
			optimizedExprs[expr] = optimizedInner;
		}
		else {
			// Keep the group for complex expressions
			optimizedExprs[expr] = new GroupExpr(cloneToken(expr->token), optimizedInner);
		}
	}

	void visit(const UnionExpr* expr) override { // []|[ab] -> [ab] or [a]|[b] -> [ab]
		expr->left->accept(this);
		expr->right->accept(this);

		auto* optimizedLeft = getOptimized(expr->left);
		auto* optimizedRight = getOptimized(expr->right);

		if (!optimizedLeft || !optimizedRight) return;

		// Check for empty alternatives
		if (dynamic_cast<CharClassExpr*>(optimizedLeft) &&
			static_cast<CharClassExpr*>(optimizedLeft)->chars.empty()) {
			optimizedExprs[expr] = optimizedRight;
			return;
		}

		if (dynamic_cast<CharClassExpr*>(optimizedRight) &&
			static_cast<CharClassExpr*>(optimizedRight)->chars.empty()) {
			optimizedExprs[expr] = optimizedLeft;
			return;
		}

		// Try to optimize patterns like (a|aa|aaa|a+) -> a+
		if (tryOptimizeRepeatedCharUnion(expr, optimizedLeft, optimizedRight)) {
			return;
		}

		// Combine character classes if both sides are character classes
		auto* leftClass = dynamic_cast<CharClassExpr*>(optimizedLeft);
		auto* rightClass = dynamic_cast<CharClassExpr*>(optimizedRight);

		if (leftClass && rightClass && leftClass->negate == rightClass->negate) {
			auto combinedChars = leftClass->chars;

			// Clone em all
			for (auto& c : rightClass->chars) {
				if (auto* charExpr = dynamic_cast<CharExpr*>(c)) {
					combinedChars.push_back(new CharExpr(cloneToken(c->token), charExpr->value));
				}
				else if (auto* rangeExpr = dynamic_cast<RangeExpr*>(c)) {
					Expr* start = nullptr;
					Expr* end = nullptr;

					if (auto* startChar = dynamic_cast<CharExpr*>(rangeExpr->start)) {
						start = new CharExpr(cloneToken(startChar->token), startChar->value);
					}

					if (auto* endChar = dynamic_cast<CharExpr*>(rangeExpr->end)) {
						end = new CharExpr(cloneToken(endChar->token), endChar->value);
					}

					if (start && end) {
						combinedChars.push_back(new RangeExpr(cloneToken(c->token), start, end));
					}
				}
			}

			optimizedExprs[expr] = new CharClassExpr(
				cloneToken(expr->token),
				combinedChars,
				leftClass->negate
			);
			return;
		}

		// No optimization possible, create a new union expression
		optimizedExprs[expr] = new UnionExpr(cloneToken(expr->token), optimizedLeft, optimizedRight);
	}

	void visit(const ConcatExpr* expr) override { // [a][] -> [a] or [][a] -> [a]
		expr->left->accept(this);
		expr->right->accept(this);

		auto* optimizedLeft = getOptimized(expr->left);
		auto* optimizedRight = getOptimized(expr->right);

		if (!optimizedLeft || !optimizedRight) return;

		// Check for empty expressions
		if (dynamic_cast<CharClassExpr*>(optimizedLeft) &&
			static_cast<CharClassExpr*>(optimizedLeft)->chars.empty()) {
			optimizedExprs[expr] = optimizedRight;
			return;
		}

		if (dynamic_cast<CharClassExpr*>(optimizedRight) &&
			static_cast<CharClassExpr*>(optimizedRight)->chars.empty()) {
			optimizedExprs[expr] = optimizedLeft;
			return;
		}

		// Create a new concatenation
		optimizedExprs[expr] = new ConcatExpr(cloneToken(expr->token), optimizedLeft, optimizedRight);
	}

	void visit(const StarExpr* expr) override { // (a*)* -> a* or empty* -> empty or (a+)* -> a* or (a?)* -> a*
		expr->expr->accept(this);
		auto* optimizedInner = getOptimized(expr->expr);

		if (!optimizedInner) return;

		// Optimize (a*)* -> a*
		if (auto* innerStar = dynamic_cast<StarExpr*>(optimizedInner)) {
			optimizedExprs[expr] = innerStar;
			return;
		}

		// Optimize empty* -> empty
		if (auto* charClass = dynamic_cast<CharClassExpr*>(optimizedInner)) {
			if (charClass->chars.empty()) {
				optimizedExprs[expr] = charClass;
				return;
			}
		}

		// Optimize (a+)* -> a*
		if (auto* innerPlus = dynamic_cast<PlusExpr*>(optimizedInner)) {
			optimizedExprs[expr] = new StarExpr(
				expr->token,
				innerPlus->expr
			);
			return;
		}

		// Optimize (a?)* -> a*
		if (auto* innerQuestion = dynamic_cast<QuestionExpr*>(optimizedInner)) {
			optimizedExprs[expr] = new StarExpr(
				expr->token,
				innerQuestion->expr
			);
			return;
		}

		// Cannot optimize further, create a new star expression
		optimizedExprs[expr] = new StarExpr(cloneToken(expr->token), optimizedInner);
	}

	void visit(const PlusExpr* expr) override { // (a+)+ -> a+ or empty+ -> empty or (a*)+ -> a*
		expr->expr->accept(this);
		auto* optimizedInner = getOptimized(expr->expr);

		if (!optimizedInner) return;

		// Optimize (a+)+ -> a+
		if (auto* innerPlus = dynamic_cast<PlusExpr*>(optimizedInner)) {
			optimizedExprs[expr] = innerPlus;
			return;
		}

		// Optimize (a*)+ -> a*
		if (auto* innerStar = dynamic_cast<StarExpr*>(optimizedInner)) {
			optimizedExprs[expr] = innerStar;
			return;
		}

		// Optimize empty+ -> empty
		if (auto* charClass = dynamic_cast<CharClassExpr*>(optimizedInner)) {
			if (charClass->chars.empty()) {
				optimizedExprs[expr] = charClass;
				return;
			}
		}

		// Cannot optimize further, create a new plus expression
		optimizedExprs[expr] = new PlusExpr(cloneToken(expr->token), optimizedInner);
	}

	void visit(const QuestionExpr* expr) override { // (a?)? -> a? or (a*)? -> a* or (a+)? -> a*
		expr->expr->accept(this);
		auto* optimizedInner = getOptimized(expr->expr);

		if (!optimizedInner) return;

		// Optimize (a?)? -> a?
		if (auto* innerQuestion = dynamic_cast<QuestionExpr*>(optimizedInner)) {
			optimizedExprs[expr] = innerQuestion;
			return;
		}

		// Optimize (a*)? -> a*
		if (auto* innerStar = dynamic_cast<StarExpr*>(optimizedInner)) {
			optimizedExprs[expr] = innerStar;
			return;
		}

		// Optimize (a+)? -> a*
		if (auto* innerPlus = dynamic_cast<PlusExpr*>(optimizedInner)) {
			optimizedExprs[expr] = new StarExpr(
				cloneToken(expr->token),
				getOptimized(innerPlus->expr)
			);
			return;
		}

		// Cannot optimize further, create a new question expression
		optimizedExprs[expr] = new QuestionExpr(cloneToken(expr->token), optimizedInner);
	}

	void visit(const RangeExpr* expr) override { // [a-a] -> a
		expr->start->accept(this);
		expr->end->accept(this);

		auto* optimizedStart = getOptimized(expr->start);
		auto* optimizedEnd = getOptimized(expr->end);

		if (!optimizedStart || !optimizedEnd) return;

		// Check if both are character expressions
		auto* startChar = dynamic_cast<CharExpr*>(optimizedStart);
		auto* endChar = dynamic_cast<CharExpr*>(optimizedEnd);

		if (startChar && endChar && startChar->value == endChar->value) { // If start and end are the same character, simplify to a single character
			optimizedExprs[expr] = new CharExpr(cloneToken(expr->token), startChar->value);
			return;
		}

		// Cannot optimize further, create a new range expression
		optimizedExprs[expr] = new RangeExpr(cloneToken(expr->token), optimizedStart, optimizedEnd);
	}

	void visit(const CharClassExpr* expr) override { // [aba] -> [ab] or [a-za] -> [a-z]
		std::vector<Expr*> optimizedChars;
		std::set<char> coveredChars;

		// First pass: Process range expressions and collect covered characters
		for (auto* c : expr->chars) {
			c->accept(this);
			auto* optimizedChar = getOptimized(c);

			if (optimizedChar) {
				if (auto* rangeExpr = dynamic_cast<RangeExpr*>(optimizedChar)) {
					// Add range to optimized chars
					auto* startChar = dynamic_cast<CharExpr*>(rangeExpr->start);
					auto* endChar = dynamic_cast<CharExpr*>(rangeExpr->end);

					if (startChar && endChar) {
						// Add all characters in the range to covered set
						for (char ch = startChar->value; ch <= endChar->value; ch++) {
							coveredChars.insert(ch);
						}

						optimizedChars.push_back(new RangeExpr(
							cloneToken(rangeExpr->token),
							new CharExpr(cloneToken(startChar->token), startChar->value),
							new CharExpr(cloneToken(endChar->token), endChar->value)
						));
					}
				}
			}
		}

		// Second pass: Process char expressions, excluding those already covered by ranges
		for (auto* c : expr->chars) {
			auto* optimizedChar = getOptimized(c);

			if (optimizedChar) {
				if (auto* charExpr = dynamic_cast<CharExpr*>(optimizedChar)) {
					// Skip if this character is already covered by a range
					if (coveredChars.find(charExpr->value) != coveredChars.end()) {
						continue;
					}

					// Check for duplicates among individual characters
					bool isDuplicate = false;
					for (auto* existing : optimizedChars) {
						if (auto* existingChar = dynamic_cast<CharExpr*>(existing)) {
							if (existingChar->value == charExpr->value) {
								isDuplicate = true;
								break;
							}
						}
					}

					if (!isDuplicate) {
						optimizedChars.push_back(new CharExpr(
							cloneToken(charExpr->token),
							charExpr->value
						));
					}
				}
			}
		}

		// Create a new character class expression
		optimizedExprs[expr] = new CharClassExpr(
			cloneToken(expr->token),
			optimizedChars,
			expr->negate
		);
	}

	~RegexOptimizer() {
		optimizedExprs.clear();
	}
};

AST* optimize_regex(const AST* ast) {
	if (!ast) return nullptr;

	RegexOptimizer optimizer;
	return optimizer.optimize(ast);
}
