#include "Undo.hpp"

#include <filesystem>
#include <system_error>
#include <fstream>
#include <array>
#include <algorithm>

using namespace std;

namespace fs = filesystem;

namespace {
bool sameFileContent(const fs::path& left, const fs::path& right) {
    std::ifstream a(left, std::ios::binary), b(right, std::ios::binary);
    if (!a || !b) return false;
    std::array<char, 64 * 1024> first{}, second{};
    while (a && b) {
        a.read(first.data(), static_cast<std::streamsize>(first.size()));
        b.read(second.data(), static_cast<std::streamsize>(second.size()));
        const auto countA = a.gcount(), countB = b.gcount();
        if (countA != countB || !std::equal(first.begin(), first.begin() + countA, second.begin())) return false;
    }
    return a.eof() && b.eof();
}
}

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
            retry.push_back(*it);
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
            // Undo juga dapat lintas volume: salin, verifikasi isi file, baru hapus sumber.
            ec.clear();
            fs::copy_file(rec.destination, target, fs::copy_options::none, ec);
            if (ec) {
                ++summary.failed;
                summary.errors.push_back(name + ": gagal undo (rename/copy): " + ec.message());
                retry.push_back(*it);
                continue;
            }
            if (!sameFileContent(rec.destination, target)) {
                error_code cleanup; fs::remove(target, cleanup);
                ++summary.failed;
                summary.errors.push_back(name + ": verifikasi salinan undo gagal; file tujuan dipertahankan");
                retry.push_back(*it);
                continue;
            }
            fs::remove(rec.destination, ec);
            if (ec) {
                error_code cleanup; fs::remove(target, cleanup);
                ++summary.failed;
                summary.errors.push_back(name + ": salinan undo dibuat tetapi file tujuan gagal dihapus: " + ec.message());
                retry.push_back(*it);
                continue;
            }
        }
        ++summary.restored;
        // Folder tujuan tidak dihapus. Bisa jadi folder eksternal milik pengguna,
        // atau sudah ada sebelum File Organizer dijalankan.
    }
    
    logger.removeSession(entries.front().sessionId);
    // tulis kembali entri yang gagal dengan urutan aslinya supaya bisa di undo ulang
    for (auto r = retry.rbegin(); r != retry.rend(); ++r) {
        logger.append(r->sessionId, r->record);
    }
    return summary;
}