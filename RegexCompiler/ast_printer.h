#pragma once

#include "ast.h"

#include <iostream>
#include <string>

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