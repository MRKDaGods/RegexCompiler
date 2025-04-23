#pragma once

#include "ast.h"

#include <iostream>
#include <string>
#include <sstream>

struct ASTPrinter : public ASTVisitor {
private:
    std::ostream& out_;
    int indentLevel_;
    const int indentSize_;

    void printIndent() const {
        for (int i = 0; i < indentLevel_ * indentSize_; i++) {
            out_ << " ";
        }
    }

public:
    ASTPrinter(std::ostream& out = std::cout, int indentSize = 2)
        : out_(out), indentLevel_(0), indentSize_(indentSize) {}

    void print(const AST* ast) {
        out_ << "AST:\n";
        indentLevel_ = 1;
        ast->root->accept(this);
        out_ << std::endl;
    }

    void visit(const CharExpr* expr) override {
        printIndent();
        out_ << "CharExpr: '" << expr->value << "'" << std::endl;
    }

    void visit(const GroupExpr* expr) override {
        printIndent();
        out_ << "GroupExpr:" << std::endl;
        indentLevel_++;
        expr->expr->accept(this);
        indentLevel_--;
    }

    void visit(const UnionExpr* expr) override {
        printIndent();
        out_ << "UnionExpr:" << std::endl;
        indentLevel_++;
        expr->left->accept(this);
        expr->right->accept(this);
        indentLevel_--;
    }

    void visit(const ConcatExpr* expr) override {
        printIndent();
        out_ << "ConcatExpr:" << std::endl;
        indentLevel_++;
        expr->left->accept(this);
        expr->right->accept(this);
        indentLevel_--;
    }

    void visit(const StarExpr* expr) override {
        printIndent();
        out_ << "StarExpr:" << std::endl;
        indentLevel_++;
        expr->expr->accept(this);
        indentLevel_--;
    }

    void visit(const PlusExpr* expr) override {
        printIndent();
        out_ << "PlusExpr:" << std::endl;
        indentLevel_++;
        expr->expr->accept(this);
        indentLevel_--;
    }

    void visit(const QuestionExpr* expr) override {
        printIndent();
        out_ << "QuestionExpr:" << std::endl;
        indentLevel_++;
        expr->expr->accept(this);
        indentLevel_--;
    }

    void visit(const RangeExpr* expr) override {
        printIndent();
        out_ << "RangeExpr:" << std::endl;
        indentLevel_++;

        printIndent();
        out_ << "Start: " << std::endl;

        indentLevel_++;
        expr->start->accept(this);
        indentLevel_--;

        printIndent();
        out_ << "End: " << std::endl;

        indentLevel_++;
        expr->end->accept(this);
        indentLevel_--;

        indentLevel_--;
    }

    void visit(const CharClassExpr* expr) override {
        printIndent();
        out_ << "CharClassExpr";
		if (expr->negate) {
			out_ << " (negated)";
		}
		out_ << ":" << std::endl;

        indentLevel_++;
        for (const auto& charExpr : expr->chars) {
            charExpr->accept(this);
        }
        indentLevel_--;
    }
};

struct RegexPrinter : public ASTVisitor {
private:
    std::ostringstream result_;

    bool needsParentheses(const Expr* expr) const {
        return (dynamic_cast<const UnionExpr*>(expr) != nullptr);
    }

public:
    RegexPrinter() {}

    std::string print(const AST* ast) {
        // Clear stream
        result_.str("");

        // Build regex
        ast->root->accept(this);
        return result_.str();
    }

    void visit(const CharExpr* expr) override {
        // Escape special regex characters
        char c = expr->value;
        if (c == '.' || c == '*' || c == '+' || c == '?' || c == '|' ||
            c == '(' || c == ')' || c == '[' || c == ']' || c == '{' ||
            c == '}' || c == '\\') {
            result_ << '\\';
        }
        result_ << c;
    }

    void visit(const GroupExpr* expr) override {
        result_ << '(';
        expr->expr->accept(this);
        result_ << ')';
    }

    void visit(const UnionExpr* expr) override {
        expr->left->accept(this);
        result_ << '|';
        expr->right->accept(this);
    }

    void visit(const ConcatExpr* expr) override {
		// Do we need parentheses around the left and right expressions?
        bool leftNeedsParens = needsParentheses(expr->left);
        bool rightNeedsParens = needsParentheses(expr->right);

        if (leftNeedsParens) result_ << '(';
        expr->left->accept(this);
        if (leftNeedsParens) result_ << ')';

        if (rightNeedsParens) result_ << '(';
        expr->right->accept(this);
        if (rightNeedsParens) result_ << ')';
    }

    void visit(const StarExpr* expr) override {
        bool needsParens = !(dynamic_cast<const CharExpr*>(expr->expr) ||
            dynamic_cast<const GroupExpr*>(expr->expr) ||
            dynamic_cast<const CharClassExpr*>(expr->expr));

        if (needsParens) result_ << '(';
        expr->expr->accept(this);
        if (needsParens) result_ << ')';

        result_ << '*';
    }

    void visit(const PlusExpr* expr) override {
        bool needsParens = !(dynamic_cast<const CharExpr*>(expr->expr) ||
            dynamic_cast<const GroupExpr*>(expr->expr) ||
            dynamic_cast<const CharClassExpr*>(expr->expr));

        if (needsParens) result_ << '(';
        expr->expr->accept(this);
        if (needsParens) result_ << ')';

        result_ << '+';
    }

    void visit(const QuestionExpr* expr) override {
        bool needsParens = !(dynamic_cast<const CharExpr*>(expr->expr) ||
            dynamic_cast<const GroupExpr*>(expr->expr) ||
            dynamic_cast<const CharClassExpr*>(expr->expr));

        if (needsParens) result_ << '(';
        expr->expr->accept(this);
        if (needsParens) result_ << ')';

        result_ << '?';
    }

    void visit(const RangeExpr* expr) override {
        expr->start->accept(this);
        result_ << '-';
        expr->end->accept(this);
    }

    void visit(const CharClassExpr* expr) override {
        result_ << '[';

        if (expr->negate) {
            result_ << '^';
        }

        for (const auto& charExpr : expr->chars) {
            charExpr->accept(this);
        }

        result_ << ']';
    }
};
