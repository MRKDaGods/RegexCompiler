#include "dfa.h"

#include <queue>
#include <set>
#include <map>
#include <algorithm>

void dfa_init(DFA* dfa) {
	dfa->startState = nullptr;
	dfa->states = std::unordered_map<int, DFAState*>();
}

void dfa_free(DFA* dfa) {
	for (auto& statePair : dfa->states) {
		delete statePair.second;
	}

	dfa->states.clear();
}

std::set<NFAState*> epsilon_closure(const std::set<NFAState*>& states) {
    std::set<NFAState*> closure = states;
    std::queue<NFAState*> queue;

    // Initialize queue with all states
    for (auto* state : states) {
        queue.push(state);
    }

	// BFS to reachable states
    while (!queue.empty()) {
        NFAState* current = queue.front();
        queue.pop();

        for (auto* transition : current->transitions) {
            if (transition->symbol == EPSILON && closure.find(transition->to) == closure.end()) {
                closure.insert(transition->to);
                queue.push(transition->to);
            }
        }
    }

    return closure;
}

std::set<char> get_input_symbols(const NFA* nfa) {
    // Get possible input symbols

    std::set<char> symbols;
    std::queue<NFAState*> queue;
    std::set<NFAState*> visited;

    queue.push(nfa->startState);
    visited.insert(nfa->startState);

    while (!queue.empty()) {
        auto* current = queue.front();
        queue.pop();

        for (auto* transition : current->transitions) {
            if (transition->symbol != EPSILON) {
                symbols.insert(transition->symbol);
            }

            if (visited.find(transition->to) == visited.end()) {
                visited.insert(transition->to);
                queue.push(transition->to);
            }
        }
    }

    return symbols;
}

std::set<NFAState*> move(const std::set<NFAState*>& states, char symbol) {
	// Get next states after input without epsilon

    std::set<NFAState*> nextStates;

    for (auto* state : states) {
        for (auto* transition : state->transitions) {
            if (transition->symbol == symbol) {
                nextStates.insert(transition->to);
            }
        }
    }

    return nextStates;
}

bool contains_accepting(const std::set<NFAState*>& states, const NFA* nfa) {
    for (auto* state : states) {
        if (std::find(nfa->acceptingStates.begin(), nfa->acceptingStates.end(), state) != nfa->acceptingStates.end()) {
            return true;
        }
    }

    return false;
}

void dfa_from_nfa(DFA* dfa, const NFA* nfa) {
    // Get all input symbols
    std::set<char> symbols = get_input_symbols(nfa);

    // Map NFA state sets to DFA states
    std::map<std::set<NFAState*>, DFAState*> stateMap;

    // Initialize with epsilon closure of NFA start state
    std::set<NFAState*> startSet = { nfa->startState };
    std::set<NFAState*> startClosure = epsilon_closure(startSet);

    // Create DFA start state
    int nextId = 0;
    auto* startState = new DFAState(nextId++);
    startState->isAccepting = contains_accepting(startClosure, nfa);

    dfa->startState = startState;
    dfa->states[startState->id] = startState;
    stateMap[startClosure] = startState;

	// BFS to process all state sets
    std::queue<std::set<NFAState*>> unprocessed;
    unprocessed.push(startClosure);

    while (!unprocessed.empty()) {
        auto currentSet = unprocessed.front();
        unprocessed.pop();

        auto* currentDFAState = stateMap[currentSet];

		// Iterate over all input symbols and enqueue new states
        for (char symbol : symbols) {
            // Get next state set
            std::set<NFAState*> nextSet = epsilon_closure(move(currentSet, symbol));

            // Skip if empty
            if (nextSet.empty()) continue;

            // Create new DFA state if needed
            if (stateMap.find(nextSet) == stateMap.end()) {
                auto* newState = new DFAState(nextId++);
                newState->isAccepting = contains_accepting(nextSet, nfa);

                dfa->states[newState->id] = newState;
                stateMap[nextSet] = newState;
                unprocessed.push(nextSet);
            }

            // Add transition
            currentDFAState->transitions[symbol] = stateMap[nextSet];
        }
    }
}

// Minimize DFA using Hopcroft's algorithm
void dfa_minimize(DFA* dfa, DFA* out) {
    if (dfa->states.empty()) {
        return;
    }

	// Accepting and non-accepting states
    std::vector<std::set<int>> partitions(2);
    for (const auto& pair : dfa->states) {
        if (pair.second->isAccepting) {
            partitions[0].insert(pair.first); // F
        }
        else {
            partitions[1].insert(pair.first); // S-F
        }
    }

    // Remove empty partitions
    partitions.erase(
        std::remove_if(partitions.begin(), partitions.end(),
            [](const std::set<int>& s) { return s.empty(); }
        ),
        partitions.end()
    );

    // Get all input symbols
    std::set<char> symbols;
    for (const auto& pair : dfa->states) {
        for (const auto& trans : pair.second->transitions) {
            symbols.insert(trans.first);
        }
    }

	// Split partitions until no more splits are possible
    bool changed = true;
    while (changed) {
        changed = false;
        std::vector<std::set<int>> newPartitions;

        for (const auto& partition : partitions) {
			// Split if size > 1
            if (partition.size() <= 1) {
                newPartitions.push_back(partition);
                continue;
            }

            // Try to split the partition for each symbol
            bool partitionSplit = false;
            for (char symbol : symbols) {
                // Partition index -> states that go to that partition on symbol
                std::map<int, std::set<int>> statesByDestPartition;

                // Group states by destination partition
                for (int stateId : partition) {
                    auto* state = dfa->states[stateId];
                    int destPartition = -1; // -1 means no transition

                    auto transIt = state->transitions.find(symbol);
                    if (transIt != state->transitions.end()) {
                        // Find which partition contains the destination state
                        for (size_t j = 0; j < partitions.size(); j++) {
                            if (partitions[j].find(transIt->second->id) != partitions[j].end()) {
                                destPartition = static_cast<int>(j);
                                break;
                            }
                        }
                    }

                    statesByDestPartition[destPartition].insert(stateId);
                }

                // If we found at least two groups, split this partition
                if (statesByDestPartition.size() > 1) {
                    for (const auto& group : statesByDestPartition) {
                        newPartitions.push_back(group.second);
                    }

                    partitionSplit = true;
                    changed = true;
                    break;
                }
            }

            // If no split occurred for this partition, keep it as is
            if (!partitionSplit) {
                newPartitions.push_back(partition);
            }
        }

        // Update partitions
        partitions = newPartitions;
    }

	// Create new DFA
    // Original state id -> new state id
    std::unordered_map<int, int> stateMapping;

    // Create new states
    // One per partition
    int nextId = 0;
    for (const auto& partition : partitions) {
		int representativeId = *partition.begin(); // Use id of first state in partition
        bool isAccepting = dfa->states[representativeId]->isAccepting;

        // Create new state
        auto* newState = new DFAState(nextId);
        newState->isAccepting = isAccepting;
        out->states[nextId] = newState;

        // Map all states in this partition to the new state
        for (int stateId : partition) {
            stateMapping[stateId] = nextId;

            // If this is the start state, set minimized DFA start state
            if (dfa->startState->id == stateId) {
                out->startState = newState;
            }
        }

        nextId++;
    }

    // Create transitions
    for (const auto& partition : partitions) {
		int representativeId = *partition.begin(); // Use id of first state in partition
        auto* oldState = dfa->states[representativeId];
        auto* newState = out->states[stateMapping[representativeId]];

        // Add transitions
        for (const auto& trans : oldState->transitions) {
            char symbol = trans.first;
            int destId = trans.second->id;
            int newDestId = stateMapping[destId];

            newState->transitions[symbol] = out->states[newDestId];
        }
    }
}

void dfa_iterate(const DFA* dfa, const std::function<void(DFAState*)>& func) {
	for (const auto& pair : dfa->states) {
		func(pair.second);
	}
}
