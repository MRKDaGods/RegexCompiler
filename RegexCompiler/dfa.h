#pragma once

#include "nfa.h"

#include <unordered_map>
#include <functional>

struct DFAState {
	int id;
	bool isAccepting;
	std::unordered_map<char, DFAState*> transitions;

	DFAState(int id) : id(id), isAccepting(false) {}
};

struct DFA {
	DFAState* startState;
	std::unordered_map<int, DFAState*> states;
};

void dfa_init(DFA* dfa);
void dfa_free(DFA* dfa);
void dfa_from_nfa(DFA* dfa, const NFA* nfa);
void dfa_minimize(DFA* dfa, DFA* out);
void dfa_iterate(const DFA* dfa, const std::function<void(DFAState*)>& func);