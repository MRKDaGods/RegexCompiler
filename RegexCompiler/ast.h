#pragma once

#include "token.h"
#include <vector>

struct ASTVisitor {
	virtual void visit(const struct CharExpr* expr) = 0;
	virtual void visit(const struct GroupExpr* expr) = 0;
	virtual void visit(const struct UnionExpr* expr) = 0;
	virtual void visit(const struct ConcatExpr* expr) = 0;
	virtual void visit(const struct StarExpr* expr) = 0;
	virtual void visit(const struct PlusExpr* expr) = 0;
	virtual void visit(const struct QuestionExpr* expr) = 0;
	virtual void visit(const struct RangeExpr* expr) = 0;
	virtual void visit(const struct CharClassExpr* expr) = 0;
};

struct Expr {
	Token* token;

	Expr(Token* token) : token(token) {}
	virtual void accept(ASTVisitor* visitor) const = 0;
};

struct CharExpr : Expr {
	char value;

	CharExpr(Token* token, char value) : Expr(token), value(value) {}
	void accept(ASTVisitor* visitor) const override {
		visitor->visit(this);
	}
};

struct GroupExpr : Expr {
	Expr* expr;

	GroupExpr(Token* token, Expr* expr) : Expr(token), expr(expr) {}
	~GroupExpr() {
		delete expr;
	}

	void accept(ASTVisitor* visitor) const override {
		visitor->visit(this);
	}
};

struct UnionExpr : Expr {
	Expr* left;
	Expr* right;

	UnionExpr(Token* token, Expr* left, Expr* right) : Expr(token), left(left), right(right) {}
	~UnionExpr() {
		delete left;
		delete right;
	}

	void accept(ASTVisitor* visitor) const override {
		visitor->visit(this);
	}
};

struct ConcatExpr : Expr {
	Expr* left;
	Expr* right;

	ConcatExpr(Token* token, Expr* left, Expr* right) : Expr(token), left(left), right(right) {}
	~ConcatExpr() {
		delete left;
		delete right;
	}

	void accept(ASTVisitor* visitor) const override {
		visitor->visit(this);
	}
};

struct StarExpr : Expr {
	Expr* expr;

	StarExpr(Token* token, Expr* expr) : Expr(token), expr(expr) {}
	~StarExpr() {
		delete expr;
	}

	void accept(ASTVisitor* visitor) const override {
		visitor->visit(this);
	}
};

struct PlusExpr : Expr {
	Expr* expr;

	PlusExpr(Token* token, Expr* expr) : Expr(token), expr(expr) {}
	~PlusExpr() {
		delete expr;
	}

	void accept(ASTVisitor* visitor) const override {
		visitor->visit(this);
	}
};

struct QuestionExpr : Expr {
	Expr* expr;

	QuestionExpr(Token* token, Expr* expr) : Expr(token), expr(expr) {}
	~QuestionExpr() {
		delete expr;
	}

	void accept(ASTVisitor* visitor) const override {
		visitor->visit(this);
	}
};

struct RangeExpr : Expr {
	Expr* start;
	Expr* end;

	RangeExpr(Token* token, Expr* start, Expr* end) : Expr(token), start(start), end(end) {}
	~RangeExpr() {
		delete start;
		delete end;
	}

	void accept(ASTVisitor* visitor) const override {
		visitor->visit(this);
	}
};

struct CharClassExpr : Expr {
	std::vector<Expr*> chars;
	bool negate;

	CharClassExpr(Token* token, const std::vector<Expr*>& chars, bool negate) : Expr(token), chars(chars), negate(negate) {}
	~CharClassExpr() {
		for (auto& c : chars) {
			delete c;
		}
	}

	void accept(ASTVisitor* visitor) const override {
		visitor->visit(this);
	}
};

struct AST {
	Expr* root;

	AST(Expr* root) : root(root) {}
	~AST() {
		delete root;
	}
};
