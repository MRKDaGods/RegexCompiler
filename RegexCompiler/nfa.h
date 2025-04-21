#pragma once

#include "ast.h"

#include <vector>
#include <functional>
#include <unordered_map>

constexpr auto EPSILON = '\0';

struct NFAState;

struct NFATransition {
	NFAState* from;
	NFAState* to;
	char symbol;

	NFATransition(NFAState* from, NFAState* to, char symbol)
		: from(from), to(to), symbol(symbol) {}
};

struct NFAState {
	bool isAccepting;
	std::vector<NFATransition*> transitions;
};

struct NFA {
	NFAState* startState;
	std::vector<NFAState*> acceptingStates;
	std::unordered_map<int, NFAState*>* stateMap; // Imported from JSON
};

void nfa_init(NFA* nfa);
void nfa_free(NFA* nfa);
void nfa_from_ast(NFA* nfa, const AST* ast);
void nfa_from_json(NFA* nfa, const std::string& json);
void nfa_iterate(const NFA* nfa, const std::function<void(NFAState*)>& func);