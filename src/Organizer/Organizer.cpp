#include "Organizer.hpp"
#include "../FolderGuard/FolderGuard.hpp"

#include <utility>

using namespace std;

namespace fs = filesystem;

vector<PlannedMove> buildPlan(const fs::path& base, bool recursive, const Classifier& classifier, OrganizeMode mode) {
    vector<PlannedMove> plan;
    for (auto& file : Scanner::scan(base, recursive)) {
        PlannedMove p;
        p.category = classifier.classify(file, mode);
        if (mode == OrganizeMode::Extension && FolderGuard::isSpecialTarget(p.category)) {
            std::string error;
            p.destinationDirectory = FolderGuard::resolveToken(p.category, &error);
            p.externalDestination = true;
            p.destinationError = error;
        } else {
            p.destinationDirectory = base / fs::u8path(p.category);
        }
        p.file = move(file);
        plan.push_back(move(p));
    }
    return plan;
}

OrganizeSummary executePlan(const vector<PlannedMove>& plan, const fs::path& base, ConflictPolicy policy, const Logger& logger, const SessionMeta& metaIn) {
    OrganizeSummary summary;
    const string sessionId = Logger::newSessionId();

    SessionMeta meta = metaIn;
    meta.baseFolder = base;
    switch (policy) {
        case ConflictPolicy::Rename:    meta.policy = "Rename";    break;
        case ConflictPolicy::Skip:      meta.policy = "Skip";      break;
        case ConflictPolicy::Overwrite: meta.policy = "Overwrite"; break;
    }
    logger.beginSession(sessionId, meta);

    for (const auto& p : plan) {
        if (!p.destinationError.empty()) {
            ++summary.failed;
            summary.errors.push_back(p.file.name + ": tujuan aturan tidak valid: " + p.destinationError);
            continue;
        }
        const MoveResult r = Mover::moveToDirectory(p.file, p.destinationDirectory.empty() ? base / fs::u8path(p.category) : p.destinationDirectory, policy);
        switch (r.status) {
            case MoveStatus::Moved:
                ++summary.moved;
                if (!logger.append(sessionId, r.record)) {
                    summary.errors.push_back(
                        p.file.name + ": dipindah, tapi gagal dicatat ke log ( tidak bisa di undo )");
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

    logger.finishSession(sessionId, summary.moved, summary.skipped, summary.failed);
    return summary;
}