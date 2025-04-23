#include "lexer.h"
#include "parser.h"
#include "ast_printer.h"
#include "nfa.h"
#include "dfa.h"
#include "automata_printer.h"
#include "optimizer.h"

#include <iostream>
#include <string>
#include <fstream>

int main() {
	std::cout << "Regex Compiler by ammar & seif" << std::endl;

	std::cout << "Enter regex: ";
	std::string regex;
	std::getline(std::cin, regex);

	// Lex
	LexerContext lexCtx;
	lexer_init(&lexCtx, regex.c_str());
	lexer_run(&lexCtx);

	// Print tokens
	std::cout << "Tokens: ";
	lexer_print_tokens(&lexCtx);

	// Parse
	ParserContext parseCtx;
	parser_init(&parseCtx, &lexCtx);
	parser_run(&parseCtx);

	// Print AST
	ASTPrinter astPrinter;
	astPrinter.print(parseCtx.ast);

	// Should we optimize the AST?
	std::cout << "Optimize AST? (y/[n]): ";
	std::string optimize;
	std::getline(std::cin, optimize);
	if (optimize == "y") {
		auto* optimizedAst = optimize_regex(parseCtx.ast);
		if (!optimizedAst) {
			std::cerr << "Failed to optimize AST" << std::endl;
			return 1;
		}

		delete parseCtx.ast;
		parseCtx.ast = optimizedAst;

		// Print optimized AST
		RegexPrinter regexPrinter;
		std::cout << "Optimized regex: " << regexPrinter.print(parseCtx.ast) << std::endl;

		std::cout << "Optimized ";
		astPrinter.print(parseCtx.ast);
	}

	// Convert AST to NFA
	NFA nfa;
	nfa_init(&nfa);

	// Should we load the NFA from JSON?
	std::cout << "Load NFA from JSON? (y/[n]): ";
	std::string loadJson;
	std::getline(std::cin, loadJson);
	if (loadJson == "y") {
		std::ifstream jsonSrc("nfa.json");
		if (!jsonSrc) {
			std::cerr << "Failed to open nfa.json" << std::endl;
			return 1;
		}

		auto json = std::string((std::istreambuf_iterator<char>(jsonSrc)), std::istreambuf_iterator<char>());
		nfa_from_json(&nfa, json);
		jsonSrc.close();
	}
	else {
		std::cout << "Loading NFA from AST..." << std::endl;
		nfa_from_ast(&nfa, parseCtx.ast);
	}

	// Should we print to console?
	std::cout << "Print NFA/DFA/MinDFA to console? (y/[n]): ";
	std::string printNfa;
	std::getline(std::cin, printNfa);
	bool printToConsole = printNfa == "y";

	// Print NFA
	AutomataPrinter printer;
	if (printToConsole) printer.printNFAToConsole(&nfa);
	printer.saveNFAToFile(&nfa, "nfa");
	system("dot -Tpng nfa.dot -o nfa.png");

	// Convert NFA to DFA
	DFA dfa;
	dfa_init(&dfa);
	dfa_from_nfa(&dfa, &nfa);

	// Print DFA
	if (printToConsole) printer.printDFAToConsole(&dfa);
	printer.saveDFAToFile(&dfa, "dfa");
	system("dot -Tpng dfa.dot -o dfa.png");

	// Get minimized DFA
	DFA minDfa;
	dfa_init(&minDfa);
	dfa_minimize(&dfa, &minDfa);

	// Print minimized DFA
	if (printToConsole) { std::cout << "Min "; printer.printDFAToConsole(&minDfa); }
	printer.saveDFAToFile(&minDfa, "min_dfa");
	system("dot -Tpng min_dfa.dot -o min_dfa.png");

	// Clean up
	dfa_free(&minDfa);
	dfa_free(&dfa);
	nfa_free(&nfa);
	parser_free(&parseCtx);
	lexer_free(&lexCtx);

	std::cout << "Done!" << std::endl;

	return 0;
}