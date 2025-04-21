#include "lexer.h"
#include "parser.h"
#include "ast_printer.h"
#include "nfa.h"
#include "dfa.h"
#include "automata_printer.h"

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

	// Convert AST to NFA
	NFA nfa;
	nfa_init(&nfa);

	//std::ifstream jsonSrc("nfa.json");
	//auto json = std::string((std::istreambuf_iterator<char>(jsonSrc)), std::istreambuf_iterator<char>());
	//nfa_from_json(&nfa, json);
	nfa_from_ast(&nfa, parseCtx.ast);

	// Print NFA
	AutomataPrinter printer;
	//printer.printNFAToConsole(&nfa);
	printer.saveNFAToFile(&nfa, "nfa");
	system("dot -Tpng nfa.dot -o nfa.png");

	// Convert NFA to DFA
	DFA dfa;
	dfa_init(&dfa);
	dfa_from_nfa(&dfa, &nfa);

	// Print DFA
	//printer.printDFAToConsole(&dfa);
	printer.saveDFAToFile(&dfa, "dfa");
	system("dot -Tpng dfa.dot -o dfa.png");

	// Get minimized DFA
	DFA minDfa;
	dfa_init(&minDfa);
	dfa_minimize(&dfa, &minDfa);

	// Print minimized DFA
	//printer.printDFAToConsole(&minDfa);
	printer.saveDFAToFile(&minDfa, "min_dfa");
	system("dot -Tpng min_dfa.dot -o min_dfa.png");

	// Clean up
	dfa_free(&minDfa);
	dfa_free(&dfa);
	nfa_free(&nfa);
	parser_free(&parseCtx);
	lexer_free(&lexCtx);

	return 0;
}