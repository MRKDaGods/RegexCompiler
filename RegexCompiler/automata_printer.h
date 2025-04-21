#pragma once

#include "nfa.h"
#include "dfa.h"

#include <iostream>
#include <fstream>
#include <unordered_map>
#include <string>
#include <sstream>
#include <iomanip>

class NFAPrinter {
protected:
	std::unordered_map<NFAState*, int> stateIds;
	int nextStateId;

	int getStateId(NFAState* state) {
		auto it = stateIds.find(state);
		if (it != stateIds.end()) {
			return it->second;
		}

		int id = nextStateId++;
		stateIds[state] = id;
		return id;
	}

	void updateStateMap(const NFA* nfa) {
		// Update state id map
		if (nfa->stateMap) {
			nextStateId = 0;
			for (const auto& pair : *nfa->stateMap) {
				stateIds[pair.second] = pair.first;
				nextStateId = std::max(nextStateId, pair.first + 1);
			}
		}
		else {
			stateIds.clear();
			nextStateId = 0;
		}
	}

public:
	NFAPrinter() : nextStateId(0) {}
	virtual bool saveToFile(const NFA* nfa, const std::string& filename) = 0;
};

class NFADotPrinter : NFAPrinter {
private:
	std::string getNodeAttributes(const NFA* nfa, NFAState* state) {
		std::stringstream ss;
		ss << "[";

		// Double circle for accepting states
		if (state->isAccepting) {
			ss << "shape=doublecircle";
		}
		else {
			ss << "shape=circle";
		}

		// Additional styling for start state
		if (state == nfa->startState) {
			ss << ", color=blue, style=bold, penwidth=2";
		}

		ss << ", label=\"" << getStateId(state) << "\"";
		ss << "]";
		return ss.str();
	}

	std::string formatSymbol(char symbol) {
		if (symbol == EPSILON) {
			return "[E]"; // Epsilon symbol
		}
		else if (symbol == '"') {
			return "\\\""; // Escape double quote
		}
		else if (symbol == '\\') {
			return "\\\\"; // Escape backslash
		}
		else if (symbol < 32 || symbol > 126) {
			// Format control characters and non-ASCII
			std::stringstream ss;
			ss << "\\\\x" << std::hex << std::setw(2) << std::setfill('0') << (int)(unsigned char)symbol;
			return ss.str();
		}
		else {
			return std::string(1, symbol);
		}
	}

public:
	virtual bool saveToFile(const NFA* nfa, const std::string& filename) override {
		std::ofstream file(filename + ".dot");
		if (!file) {
			return false;
		}

		file << generateDotString(nfa);
		file.close();
		return true;
	}

	std::string generateDotString(const NFA* nfa) {
		updateStateMap(nfa);

		std::stringstream ss;
		ss << "digraph NFA {\n";
		ss << "    rankdir=LR;\n";
		ss << "    node [fontname=\"Helvetica\"];\n";
		ss << "    edge [fontname=\"Helvetica\"];\n\n";

		// Entry point
		ss << "    qi [shape=point, label=\"\"];\n";

		// First pass - create all nodes
		std::unordered_map<NFAState*, bool> visited;
		createNodes(nfa, nfa->startState, visited, ss);

		// Connect entry point to start state
		ss << "    qi -> " << getStateId(nfa->startState) << ";\n\n";

		// Second pass - create all transitions
		visited.clear();
		createEdges(nfa, nfa->startState, visited, ss);

		ss << "}\n";
		return ss.str();
	}

	void printToConsole(const NFA* nfa, std::ostream& out = std::cout) {
		updateStateMap(nfa);

		out << "NFA Structure:\n";
		out << "=============\n";

		// Assign IDs to all states (BFS)
		std::vector<NFAState*> queue;
		std::unordered_map<NFAState*, bool> visited;

		queue.push_back(nfa->startState);
		visited[nfa->startState] = true;
		getStateId(nfa->startState);

		while (!queue.empty()) {
			NFAState* state = queue.front();
			queue.erase(queue.begin());

			for (auto& transition : state->transitions) {
				if (!visited[transition->to]) {
					visited[transition->to] = true;
					queue.push_back(transition->to);
					getStateId(transition->to);
				}
			}
		}

		// Print states
		out << "States: " << stateIds.size() << "\n";
		out << "Start State: q" << getStateId(nfa->startState) << "\n";

		out << "Accepting States: ";
		for (auto& state : nfa->acceptingStates) {
			out << "q" << getStateId(state) << " ";
		}
		out << "\n\n";

		// Print transitions
		out << "Transitions:\n";

		visited.clear();
		queue.clear();
		queue.push_back(nfa->startState);
		visited[nfa->startState] = true;

		while (!queue.empty()) {
			NFAState* state = queue.front();
			queue.erase(queue.begin());

			out << "  q" << getStateId(state);
			if (state->isAccepting) {
				out << " (accepting)";
			}

			if (state == nfa->startState) {
				out << " (start)";
			}

			out << ":\n";

			for (auto& transition : state->transitions) {
				std::string symbol;
				if (transition->symbol == EPSILON) {
					symbol = "[E]";
				}
				else {
					symbol = "'";
					if (transition->symbol == '\'' || transition->symbol == '\\') {
						symbol += '\\';
					}
					symbol += transition->symbol;
					symbol += "'";
				}

				out << "    --" << symbol << "--> q" << getStateId(transition->to) << "\n";

				if (!visited[transition->to]) {
					visited[transition->to] = true;
					queue.push_back(transition->to);
				}
			}

			out << "\n";
		}
	}

private:
	void createNodes(const NFA* nfa, NFAState* state, std::unordered_map<NFAState*, bool>& visited, std::stringstream& ss) {
		// Recursively create all nodes

		if (visited[state]) {
			return;
		}

		visited[state] = true;

		ss << "    " << getStateId(state) << " " << getNodeAttributes(nfa, state) << ";\n";

		for (auto& transition : state->transitions) {
			if (!visited[transition->to]) {
				createNodes(nfa, transition->to, visited, ss);
			}
		}
	}

	void createEdges(const NFA* nfa, NFAState* state, std::unordered_map<NFAState*, bool>& visited, std::stringstream& ss) {
		// Recursively create all edges

		if (visited[state]) {
			return;
		}

		visited[state] = true;

		for (auto& transition : state->transitions) {
			// Add the transition with its symbol as label
			ss << "    " << getStateId(state) << " -> "
				<< getStateId(transition->to) << " [label=\""
				<< formatSymbol(transition->symbol) << "\"];\n";

			if (!visited[transition->to]) {
				createEdges(nfa, transition->to, visited, ss);
			}
		}
	}
};

class NFAJsonPrinter : NFAPrinter {
public:
	virtual bool saveToFile(const NFA* nfa, const std::string& filename) override {
		std::ofstream file(filename + ".json");
		if (!file) {
			return false;
		}

		file << generateJsonString(nfa);
		file.close();
		return true;
	}

	std::string generateJsonString(const NFA* nfa) {
		updateStateMap(nfa);

		std::stringstream ss;
		ss << "{\n";

		// Write starting state
		ss << "  \"startingState\": \"S" << getStateId(nfa->startState) << "\",\n";

		// Write all states
		nfa_iterate(nfa, [&ss, this](NFAState* state) {
			// Write state name
			ss << "  \"S" << getStateId(state) << "\": {\n";

			// Is terminating?
			ss << "    \"isTerminatingState\": " << (state->isAccepting ? "true" : "false") << ",\n";

			// Write transitions
			std::unordered_map<char, std::vector<NFAState*>> transitionMap;
			for (const auto& transition : state->transitions) {
				transitionMap[transition->symbol].push_back(transition->to);
			}

			for (const auto& [symbol, states] : transitionMap) {
				ss << "    \"" << (symbol == EPSILON ? "[E]" : std::string(1, symbol))
					<< "\": ";

				if (states.size() > 1) {
					ss << "[";

					for (const auto& s : states) {
						ss << "\"S" << getStateId(s) << "\", ";
					}

					ss.seekp(-2, std::ios_base::end); // Remove last comma
					ss << "]";
				}
				else {
					ss << "\"S" << getStateId(states[0]) << "\"";
				}

				ss << ",\n";
			}

			// Remove last comma
			ss.seekp(-2, std::ios_base::end);

			ss << "\n  },\n";
		});

		// Remove last comma
		ss.seekp(-2, std::ios_base::end);

		ss << "\n}\n";
		return ss.str();
	}
};

class DFAPrinter {
public:
	virtual bool saveToFile(const DFA* dfa, const std::string& filename) = 0;
};

class DFADotPrinter : DFAPrinter {
private:
	std::string formatSymbol(char symbol) {
		if (symbol == '"') {
			return "\\\""; // Escape double quote
		}
		else if (symbol == '\\') {
			return "\\\\"; // Escape backslash
		}
		else if (symbol < 32 || symbol > 126) {
			// Format control characters and non-ASCII
			std::stringstream ss;
			ss << "\\\\x" << std::hex << std::setw(2) << std::setfill('0') << (int)(unsigned char)symbol;
			return ss.str();
		}
		else {
			return std::string(1, symbol);
		}
	}

public:
	DFADotPrinter() {}

	virtual bool saveToFile(const DFA* dfa, const std::string& filename) override {
		std::ofstream file(filename + ".dot");
		if (!file) {
			return false;
		}

		file << generateDotString(dfa);
		file.close();
		return true;
	}

	std::string generateDotString(const DFA* dfa) {
		std::stringstream ss;
		ss << "digraph DFA {\n";
		ss << "    rankdir=LR;\n";
		ss << "    node [fontname=\"Helvetica\"];\n";
		ss << "    edge [fontname=\"Helvetica\"];\n\n";

		// Add a special node for the entry point
		ss << "    qi [shape=point, label=\"\"];\n";

		// Create all nodes
		for (const auto& statePair : dfa->states) {
			ss << "    " << statePair.first << " [";

			// Double circle for accepting states
			if (statePair.second->isAccepting) {
				ss << "shape=doublecircle";
			}
			else {
				ss << "shape=circle";
			}

			// Additional styling for start state
			if (statePair.second == dfa->startState) {
				ss << ", color=blue, style=bold, penwidth=2";
			}

			ss << ", label=\"" << statePair.first << "\"";
			ss << "];\n";
		}

		// Connect entry point to start state
		ss << "    qi -> " << dfa->startState->id << ";\n\n";

		// Create all transitions
		for (const auto& statePair : dfa->states) {
			int fromId = statePair.first;
			const DFAState* state = statePair.second;

			for (const auto& transition : state->transitions) {
				char symbol = transition.first;
				int toId = transition.second->id;

				ss << "    " << fromId << " -> " << toId << " [label=\""
					<< formatSymbol(symbol) << "\"];\n";
			}
		}

		ss << "}\n";
		return ss.str();
	}

	void printToConsole(const DFA* dfa, std::ostream& out = std::cout) {
		out << "DFA Structure:\n";
		out << "=============\n";

		// Print states
		out << "States: " << dfa->states.size() << "\n";
		out << "Start State: q" << dfa->startState->id << "\n";

		out << "Accepting States: ";
		for (const auto& statePair : dfa->states) {
			if (statePair.second->isAccepting) {
				out << "q" << statePair.first << " ";
			}
		}
		out << "\n\n";

		// Print transitions
		out << "Transitions:\n";

		for (const auto& statePair : dfa->states) {
			int stateId = statePair.first;
			const DFAState* state = statePair.second;

			out << "  q" << stateId;
			if (state->isAccepting) {
				out << " (accepting)";
			}
			if (state == dfa->startState) {
				out << " (start)";
			}
			out << ":\n";

			for (const auto& transition : state->transitions) {
				char symbol = transition.first;
				int toId = transition.second->id;

				std::string symbolStr = "'";
				if (symbol == '\'' || symbol == '\\') {
					symbolStr += '\\';
				}
				symbolStr += symbol;
				symbolStr += "'";

				out << "    --" << symbolStr << "--> q" << toId << "\n";
			}
			out << "\n";
		}
	}
};

class DFAJsonPrinter : DFAPrinter {
public:
	virtual bool saveToFile(const DFA* dfa, const std::string& filename) override {
		std::ofstream file(filename + ".json");
		if (!file) {
			return false;
		}

		file << generateJsonString(dfa);
		file.close();
		return true;
	}

	std::string generateJsonString(const DFA* dfa) {
		std::stringstream ss;
		ss << "{\n";

		// Write starting state
		ss << "  \"startingState\": \"S" << dfa->startState->id << "\",\n";

		// Write all states
		dfa_iterate(dfa, [&ss, this](DFAState* state) {
			// Write state name
			ss << "  \"S" << state->id << "\": {\n";

			// Is terminating?
			ss << "    \"isTerminatingState\": " << (state->isAccepting ? "true" : "false") << ",\n";

			// Write transitions
			for (const auto& [symbol, target] : state->transitions) {
				ss << "    \"" << (symbol == EPSILON ? "[E]" : std::string(1, symbol)) << "\": ";
				ss << "\"S" << target->id << "\"";
				ss << ",\n";
			}

			// Remove last comma
			ss.seekp(-2, std::ios_base::end);

			ss << "\n  },\n";
		});

		// Remove last comma
		ss.seekp(-2, std::ios_base::end);

		ss << "\n}\n";
		return ss.str();
	}
};

class AutomataPrinter {
private:
	NFADotPrinter nfaDotPrinter;
	NFAJsonPrinter nfaJsonPrinter;
	DFADotPrinter dfaDotPrinter;
	DFAJsonPrinter dfaJsonPrinter;

public:
	// NFA printing functions
	bool saveNFAToFile(const NFA* nfa, const std::string& filename) {
		return nfaDotPrinter.saveToFile(nfa, filename) &&
			nfaJsonPrinter.saveToFile(nfa, filename);
	}

	std::string generateNFADotString(const NFA* nfa) {
		return nfaDotPrinter.generateDotString(nfa);
	}

	void printNFAToConsole(const NFA* nfa, std::ostream& out = std::cout) {
		nfaDotPrinter.printToConsole(nfa, out);
	}

	// DFA printing functions
	bool saveDFAToFile(const DFA* dfa, const std::string& filename) {
		return dfaDotPrinter.saveToFile(dfa, filename) && 
			dfaJsonPrinter.saveToFile(dfa, filename);
	}

	std::string generateDFADotString(const DFA* dfa) {
		return dfaDotPrinter.generateDotString(dfa);
	}

	void printDFAToConsole(const DFA* dfa, std::ostream& out = std::cout) {
		dfaDotPrinter.printToConsole(dfa, out);
	}
};
