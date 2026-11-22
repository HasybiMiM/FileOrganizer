#include "Organizer.hpp"

#include <utility>

using namespace std;

namespace fs = filesystem;

vector<PlannedMove> buildPlan(const fs::path& base, bool recursive, const Classifier& classifier, OrganizeMode mode) {
    vector<PlannedMove> plan;
    for (auto& file : Scanner::scan(base, recursive)) {
        PlannedMove p;
        p.category = classifier.classify(file, mode);
        p.file = move(file);
        plan.push_back(move(p));
    }
    return plan;
}

OrganizeSummary executePlan(const vector<PlannedMove>& plan, const fs::path& base, ConflictPolicy policy, const Logger& logger) {
    OrganizeSummary summary;
    const string sessionId = Logger::newSessionId();

    for (const auto& p : plan) {
        const MoveResult r = Mover::moveToCategory(p.file, base, p.category, policy);
        switch (r.status) {
            case MoveStatus::Moved:
                ++summary.moved;
                if (!logger.append(sessionId, r.record)) {
                    summary.errors.push_back(
                        p.file.name + ": dipindah, tapi gagal dicatat ke log ( tidak bisa di undo )"
                    );
                }
            break;
            case MoveStatus::Skipped:
                ++summary.skipped;
            break;
            case MoveStatus::Failed:
                ++summary.failed;
                summary.errors.push_back(p.file.name + "; " + r.message);
            break;
        }
    }
    return summary;
}