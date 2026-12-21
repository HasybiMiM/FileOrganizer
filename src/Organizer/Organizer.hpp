#pragma once
#include <filesystem>
#include <string>
#include <vector>
#include "../Classifier/Classifier.hpp"
#include "../Logger/Logger.hpp"
#include "../Mover/Mover.hpp"
#include "../Scanner/Scanner.hpp"

using namespace std;

struct PlannedMove {
    FileInfo file;
    string category;
    filesystem::path destinationDirectory;
    bool externalDestination = false;
    string destinationError;
};

struct OrganizeSummary {
    int moved = 0;
    int skipped = 0;
    int failed = 0;
    vector<string> errors;
};

vector<PlannedMove> buildPlan(const filesystem::path& base, bool recursive, const Classifier& classifier, OrganizeMode mode);

OrganizeSummary executePlan(const vector<PlannedMove>& plan, const filesystem::path& base, ConflictPolicy policy, const Logger& logger, const SessionMeta& meta = SessionMeta());