#pragma once
#include <string>
#include <vector>
#include "../Logger/Logger.hpp"

using namespace std;

struct UndoSummary {
    bool hadSession = false;
    int restored = 0;
    int failed = 0;
    vector<string> errors;
};

UndoSummary undoLastSession(const Logger& logger);