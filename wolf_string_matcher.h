#ifndef wolf_string_matcher_h
#define wolf_string_matcher_h

#include <cstring>
#include <stdio.h>
#include <vector>

#include "wolf_memory_manager.h"

using std::vector;

template<typename T> struct StringMatchNode {
    char* charMatches = nullptr;
    StringMatchNode<T>* matchNodes = nullptr;
    T* result = nullptr;

    T* checkResult(const char* compString, int position, T* defaultResult) {
        if(position == strlen(compString)) {
            if(result == nullptr) return defaultResult;
            return result;
        }

        if(charMatches == nullptr) return defaultResult;

        for(int i = 0; i < strlen(charMatches); i++) {
            if(compString[position] == charMatches[i]) {
                return matchNodes[i].checkResult(compString, position + 1, defaultResult);
            }
        }

        return defaultResult;
    }
};

template<typename T> struct StringMatcher {
    StringMatchNode<T> startNode;

    StringMatcher<T>() {
        startNode = {};
    }

    StringMatcher<T>(vector<const char*> matchStrings, vector<T*> results) {
        for(int i = 0; i < matchStrings.size(); i++) {
            addString(matchStrings[i], &results[i]);
        }
    }

    void addString(const char* matchString, T* result) {
        StringMatchNode<T>* node = &startNode;

        for(int i = 0; i < strlen(matchString); i++) {
            if(node->charMatches != nullptr) {
                bool foundMatch = false;

                for(int j = 0; j < strlen(node->charMatches); j++) {
                    if(node->charMatches[j] == matchString[i]) {
                        foundMatch = true;
                        node = &node->matchNodes[j];
                        break;
                    }
                }

                if(!foundMatch) {
                    size_t oldSize = strlen(node->charMatches);
                    char* newCharMatches = new char[oldSize + 2];

                    for(int j = 0; j < oldSize; j++) {
                        newCharMatches[j] = node->charMatches[j];
                    }
                    newCharMatches[oldSize] = matchString[i];
                    newCharMatches[oldSize + 1] = '\0';

                    delete[] node->charMatches;
                    node->charMatches = newCharMatches;

                    StringMatchNode<T> newNode = {};
                    int nodeSize =  sizeof(newNode);
                    node->matchNodes = (StringMatchNode<T>*) reallocate(
                            node->matchNodes, oldSize * nodeSize, (oldSize + 1)  * nodeSize);
                    
                    node->matchNodes[oldSize] = newNode;

                    node = &node->matchNodes[oldSize];
                }

                continue;
            }
            
            node->charMatches = new char[2]{matchString[i], '\0'};
            node->matchNodes = new StringMatchNode<T>[1]{{}};

            node = &node->matchNodes[0];
        }

        node->result = result;
    }

    T* checkResult(const char* compString, T* defaultResult) {
        return startNode.checkResult(compString, 0, defaultResult);
    }
};

#endif