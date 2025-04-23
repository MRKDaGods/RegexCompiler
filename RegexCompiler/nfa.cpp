#include "nfa.h"
#include "parser.h"

#include <unordered_map>
#include <sstream>
#include <iostream>
#include <set>

void nfa_add_transition(NFAState* from, NFAState* to, char symbol) {
    auto* transition = new NFATransition(from, to, symbol);
    from->transitions.push_back(transition);
}

void nfa_add_epsilon_transition(NFAState* from, NFAState* to) {
    nfa_add_transition(from, to, EPSILON);
}

void nfa_set_accepting(NFAState* state, bool isAccepting) {
    state->isAccepting = isAccepting;
}

struct NFAFragment {
    NFAState* start;
    NFAState* accept;

    NFAFragment(NFAState* start, NFAState* accept)
        : start(start), accept(accept) {}
};

struct ThompsonVisitor : public ASTVisitor {
	NFAFragment* result; // Keep track of the current NFA fragment so that we end up with one accepting state

    ThompsonVisitor() : result(nullptr) {}

    void visit(const CharExpr* expr) override {
        auto* start = new NFAState();
        auto* accept = new NFAState();

        // Create character transition
        nfa_add_transition(start, accept, expr->value);

        // Set result fragment
        result = new NFAFragment(start, accept);
    }

    void visit(const GroupExpr* expr) override {
        expr->expr->accept(this);
    }

    void visit(const UnionExpr* expr) override {
        // Process left expression
        expr->left->accept(this);
        NFAFragment* left = result;

        // Process right expression
        expr->right->accept(this);
        NFAFragment* right = result;

        // Create new start and accept states
        auto* start = new NFAState();
        auto* accept = new NFAState();

        // Connect with epsilon transitions
        nfa_add_epsilon_transition(start, left->start);
        nfa_add_epsilon_transition(start, right->start);
        nfa_add_epsilon_transition(left->accept, accept);
        nfa_add_epsilon_transition(right->accept, accept);

        // Set result fragment
        result = new NFAFragment(start, accept);

        delete left;
        delete right;
    }

    void visit(const ConcatExpr* expr) override {
        // Process left expression
        expr->left->accept(this);
        NFAFragment* left = result;

        // Process right expression
        expr->right->accept(this);
        NFAFragment* right = result;

        // Connect left's accept state to right's start state
        nfa_add_epsilon_transition(left->accept, right->start);

        // Set result fragment
        result = new NFAFragment(left->start, right->accept);

        delete left;
        delete right;
    }

    void visit(const StarExpr* expr) override {
        // Process the contained expression
        expr->expr->accept(this);
        NFAFragment* inner = result;

        // Create new start and accept states
        auto* start = new NFAState();
        auto* accept = new NFAState();

        // Connect with epsilon transitions
        nfa_add_epsilon_transition(start, inner->start);            // Allow entering the loop
        nfa_add_epsilon_transition(start, accept);                  // Allow bypassing the loop
        nfa_add_epsilon_transition(inner->accept, inner->start);    // Allow repeating
        nfa_add_epsilon_transition(inner->accept, accept);          // Allow exiting the loop

        // Set result fragment
        result = new NFAFragment(start, accept);

        delete inner;
    }

    void visit(const PlusExpr* expr) override {
        // Process the contained expression
        expr->expr->accept(this);
        NFAFragment* inner = result;

        // Create new accept state
        auto* accept = new NFAState();

        // Connect with epsilon transitions
        nfa_add_epsilon_transition(inner->accept, inner->start);  // Allow repeating
        nfa_add_epsilon_transition(inner->accept, accept);        // Allow exiting the loop

        // Set result fragment
        result = new NFAFragment(inner->start, accept);

        delete inner;
    }

    void visit(const QuestionExpr* expr) override {
        expr->expr->accept(this);
        NFAFragment* inner = result;

        // Create new start and accept states
        auto* start = new NFAState();
        auto* accept = new NFAState();

        // Connect with epsilon transitions
        nfa_add_epsilon_transition(start, inner->start);    // Allow going through expr
        nfa_add_epsilon_transition(start, accept);          // Allow skipping expr
        nfa_add_epsilon_transition(inner->accept, accept);  // Exit from expr

        // Set result fragment
        result = new NFAFragment(start, accept);

        delete inner;
    }

    void visit(const RangeExpr* expr) override {
        // Create new start and accept states
        auto* start = new NFAState();
        auto* accept = new NFAState();

        // Get character range
        auto startChar = static_cast<const CharExpr*>(expr->start)->value;
        auto endChar = static_cast<const CharExpr*>(expr->end)->value;

        // Create transitions for each character in the range
        for (char c = startChar; c <= endChar; c++) {
            nfa_add_transition(start, accept, c);
        }

        // Set result fragment
        result = new NFAFragment(start, accept);
    }

    void visit(const CharClassExpr* expr) override {
        // Create new start and accept states
        auto* start = new NFAState();
        auto* accept = new NFAState();

        if (expr->negate) {
            // Collect all characters defined in the class
            std::set<char> includedChars;

            for (const auto& charExpr : expr->chars) {
                if (const CharExpr* cexpr = dynamic_cast<const CharExpr*>(charExpr)) {
                    includedChars.insert(cexpr->value);
                }
                else if (const RangeExpr* rexpr = dynamic_cast<const RangeExpr*>(charExpr)) {
                    // For ranges, include all characters in the range
                    auto startChar = static_cast<const CharExpr*>(rexpr->start)->value;
                    auto endChar = static_cast<const CharExpr*>(rexpr->end)->value;

                    for (char c = startChar; c <= endChar; c++) {
                        includedChars.insert(c);
                    }
                }
            }

            // Add transitions for all characters NOT in the class
            for (auto* c = parser_charset(); *c; c++) {
                // Check if character is in the included set
                if (includedChars.find(*c) == includedChars.end()) {
                    // Character is not in the set, so include it in negated class
                    nfa_add_transition(start, accept, *c);
                }
            }
        }
        else {
            // Process each character or range in the class
            for (const auto& charExpr : expr->chars) {
                if (const CharExpr* cexpr = dynamic_cast<const CharExpr*>(charExpr)) {
                    nfa_add_transition(start, accept, cexpr->value);
                }
                else if (const RangeExpr* rexpr = dynamic_cast<const RangeExpr*>(charExpr)) {
                    // Save the current start and accept states for the character class
                    auto* classStart = start;
                    auto* classAccept = accept;

                    // Visit the range expression
                    rexpr->accept(this);

                    // Get the fragment created by the range visitor
                    NFAState* rangeStart = result->start;
                    NFAState* rangeAccept = result->accept;

                    // Connect the range's fragment to our character class fragment
                    // Add epsilon transitions from our class start to range start
                    // and from range accept to class accept
                    nfa_add_epsilon_transition(classStart, rangeStart);
                    nfa_add_epsilon_transition(rangeAccept, classAccept);

                    // Clean up the range fragment, but not the states
                    delete result;

                    // Restore the character class fragment
                    result = new NFAFragment(classStart, classAccept);
                }
            }
        }

        // Set result fragment
        result = new NFAFragment(start, accept);
    }
};

void nfa_init(NFA* nfa) {
    nfa->startState = nullptr;
    nfa->acceptingStates.clear();
    nfa->stateMap = nullptr;
}

void nfa_free(NFA* nfa) {
    // First gather all states
    std::vector<NFAState*> allStates;
    std::vector<NFATransition*> allTransitions;

    // Use BFS to find all states
    std::vector<NFAState*> queue;
    std::unordered_map<NFAState*, bool> visited;

    if (nfa->startState) {
        queue.push_back(nfa->startState);
        visited[nfa->startState] = true;
    }

    while (!queue.empty()) {
        NFAState* state = queue.back();
        queue.pop_back();
        allStates.push_back(state);

        for (auto& transition : state->transitions) {
            allTransitions.push_back(transition);

            if (!visited[transition->to]) {
                visited[transition->to] = true;
                queue.push_back(transition->to);
            }
        }
    }

    // Free all transitions
    for (auto& transition : allTransitions) {
        delete transition;
    }

    // Free all states
    for (auto& state : allStates) {
        delete state;
    }

    if (nfa->stateMap) {
		delete nfa->stateMap;
    }

    nfa->startState = nullptr;
    nfa->acceptingStates.clear();
	nfa->stateMap = nullptr;
}

void nfa_from_ast(NFA* nfa, const AST* ast) {
    nfa_init(nfa);

    ThompsonVisitor visitor;
    ast->root->accept(&visitor);

    // Set NFA start state and accepting state
    nfa->startState = visitor.result->start;
    nfa_set_accepting(visitor.result->accept, true);
    nfa->acceptingStates.push_back(visitor.result->accept);

    // Clean up fragment
    delete visitor.result;
}

void nfa_from_json(NFA* nfa, const std::string& json) {
    /*{
        "startingState": "S0",
            "S0" : {
            "isTerminatingState": false,
                "A" : "S1",
                "B" : "S0"
        },
            "S1" : {
            "isTerminatingState": true,
                "A" : "S1",
                "B" : "S1"
        }
    }*/

	// Parse JSON and create NFA
	std::istringstream ss(json);

    // im bored so we'll manually do it
	auto skipWs = [&ss]() {
		while (isspace(ss.peek())) {
            ss.get();
		}
	};

    auto skipChar = [&]() {
        skipWs();
        ss.get();
    };

    auto readString = [&]() {
		skipWs();

		if (ss.peek() != '"') {
			throw std::runtime_error("Expected '\"'");
		}

        ss.get();

		std::string str;
        while (ss.peek() != '"') {
            str += ss.get();
        }

		skipChar();
		return str;
    };

	auto readBool = [&]() {
		skipWs();
		
        std::string str;
		while (isalpha(ss.peek())) {
			str += ss.get();
		}

		if (str == "true") {
			return true;
		}
		else if (str == "false") {
			return false;
		}

		throw std::runtime_error("Expected 'true' or 'false'");
	};

	auto tryConsumeComma = [&]() {
		skipWs();

		if (ss.peek() == ',') {
			skipChar();
		}
	};

    // Skip {
	skipChar();

	// Read starting state
    if (readString() != "startingState") {
		throw std::runtime_error("Expected 'startingState'");
    }

	// Skip :
	skipChar();

	// Read starting state name
	std::string startStateName = readString();
	if (startStateName.empty()) {
		throw std::runtime_error("Expected state name");
	}

	// Create state map
	nfa->stateMap = new std::unordered_map<int, NFAState*>();

    auto getOrCreateState = [&nfa](const std::string& name) {
		auto id = std::stoi(name.substr(1));

		auto it = nfa->stateMap->find(id);
        if (it != nfa->stateMap->end()) {
            return it->second;
        }

		auto* state = new NFAState();
		state->isAccepting = false;
		nfa->stateMap->emplace(id, state);

		return state;
    };

	nfa->startState = getOrCreateState(startStateName);
	tryConsumeComma();

	// Read all states
    while (ss.peek() != '}') {
        auto stateName = readString();
        auto* state = getOrCreateState(stateName);

        // Skip :
        skipChar();

        // Skip {
        skipChar();

        // Read isTerminatingState
        if (readString() != "isTerminatingState") {
            throw std::runtime_error("Expected 'isTerminatingState'");
        }

        // Skip :
        skipChar();

        // Read isTerminatingState value
        bool isAccepting = readBool();
        state->isAccepting = isAccepting;
		if (isAccepting) {
			nfa->acceptingStates.push_back(state);
		}

        // Consume comma
        tryConsumeComma();

        // Read transitions
        while (ss.peek() != '}') {
            auto symbol = readString();
            if (symbol == "[E]") {
                symbol = EPSILON;
            }

            // Skip :
            skipChar();
			skipWs();

            // Read destination state
            // Either a string or an array of strings
            if (ss.peek() == '[') {
                skipChar();
                while (ss.peek() != ']') {
                    auto destStateName = readString();
                    auto* destState = getOrCreateState(destStateName);
                    nfa_add_transition(state, destState, symbol[0]);
                    tryConsumeComma();
                }

                // Skip ]
                skipChar();
            }
            else {
                auto destStateName = readString();
                auto* destState = getOrCreateState(destStateName);
				nfa_add_transition(state, destState, symbol[0]);
            }

			// Consume comma
			tryConsumeComma();
        }

		// Skip }
        skipChar();

		// Consume comma
		tryConsumeComma();
    }

    // Done
}

void nfa_iterate(const NFA* nfa, const std::function<void(NFAState*)>& func) {
    // BFS iterator

	std::vector<NFAState*> queue;
	std::unordered_map<NFAState*, bool> visited;

	if (nfa->startState) {
		queue.push_back(nfa->startState);
		visited[nfa->startState] = true;
	}

    while (!queue.empty()) {
        auto* state = queue.front();
        queue.erase(queue.begin());

        // Execute iterator
		func(state);

        for (auto& transition : state->transitions) {
            if (!visited[transition->to]) {
                visited[transition->to] = true;
                queue.push_back(transition->to);
            }
        }
    }
}
