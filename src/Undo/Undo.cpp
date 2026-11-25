#include "Undo.hpp"

#include <filesystem>
#include <system_error>

using namespace std;

namespace fs = filesystem;

UndoSummary undoLastSession(const Logger& logger) {
    UndoSummary summary;
    const vector<logEntry> entries = logger.lastSession();
    if (entries.empty()) return summary;
    summary.hadSession = true;

    vector<logEntry> retry;

    for (auto it = entries.rbegin(); it != entries.rend(); ++it) {
        const MoveRecord& rec = it->record;
        const string name = rec.destination.filename().string();
        error_code ec;

        if (!fs::exists(rec.destination, ec)) {
            ++summary.failed;
            summary.errors.push_back(name + ": file tidak ditemukan di lokasi tujuan");
            continue;
        }

        const fs::path target = Mover::uniquePath(rec.source);

        fs::create_directories(target.parent_path(), ec);
        if (ec) {
            ++summary.failed;
            summary.errors.push_back(name + ": gagal membuat folder asal: " + ec.message());
            retry.push_back(*it);
            continue;
        }

        fs::rename(rec.destination, target, ec);
        if (ec) {
            ++summary.failed;
            summary.errors.push_back(name + ": gagal undo: " + ec.message());
            retry.push_back(*it);
            continue;
        }
        ++summary.restored;

        const fs::path dir = rec.destination.parent_path();
        if (fs::is_empty(dir, ec) && !ec) fs::remove(dir, ec);
    }
    
    logger.removeSession(entries.front().sessionId);
    // tulis kembali entri yang gagal dengan urutan aslinya supaya bisa di undo ulang
    for (auto r = retry.rbegin(); r != retry.rend(); ++r) {
        logger.append(r->sessionId, r->record);
    }
    return summary;
}