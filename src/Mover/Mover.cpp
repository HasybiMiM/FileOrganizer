#include "Mover.hpp"
#include "../FolderGuard/FolderGuard.hpp"
#include <system_error>
#include <fstream>
#include <array>
#include <algorithm>

using namespace std;
namespace fs = std::filesystem;

fs::path Mover::uniquePath(const fs::path& target) {
    error_code ec;
    if (!fs::exists(target, ec)) return target;
    const fs::path dir = target.parent_path();
    const string stem = target.stem().string(), ext = target.extension().string();
    for (int n = 1;; ++n) {
        fs::path candidate = dir / (stem + " (" + to_string(n) + ")" + ext);
        if (!fs::exists(candidate, ec)) return candidate;
    }
}

MoveResult Mover::moveToCategory(const FileInfo& file, const fs::path& baseFolder, const string& category, ConflictPolicy policy) {
    return moveToDirectory(file, baseFolder / fs::u8path(category), policy);
}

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

MoveResult Mover::moveToDirectory(const FileInfo& file, const fs::path& destinationDirectory, ConflictPolicy policy) {
    MoveResult result;
    result.record.source = file.path;
    string reason;
    if (!FolderGuard::isSafeDestination(destinationDirectory, &reason)) {
        result.message = "Tujuan ditolak FolderGuard: " + reason;
        return result;
    }
    error_code ec;
    if (fs::exists(destinationDirectory, ec) && fs::equivalent(file.path.parent_path(), destinationDirectory, ec) && !ec) {
        result.status = MoveStatus::Skipped;
        result.message = "File sudah berada di folder tujuan.";
        return result;
    }
    ec.clear();
    fs::create_directories(destinationDirectory, ec);
    if (ec) { result.message = "Gagal membuat folder tujuan: " + ec.message(); return result; }

    fs::path dest = destinationDirectory / fs::u8path(file.name);
    if (fs::exists(dest, ec)) {
        if (policy == ConflictPolicy::Skip) { result.status = MoveStatus::Skipped; result.message = "File sudah ada di folder tujuan."; return result; }
        if (policy == ConflictPolicy::Rename) dest = uniquePath(dest);
        else {
            // Jangan menghapus file lama sebelum file pengganti siap dipindahkan.
            result.message = "Mode timpa belum aman untuk file yang perlu dapat di-undo; gunakan Rename atau Skip.";
            return result;
        }
    }

    fs::rename(file.path, dest, ec);
    if (ec) {
        // rename lintas volume gagal pada Windows dan beberapa filesystem.
        ec.clear();
        fs::copy_file(file.path, dest, fs::copy_options::none, ec);
        if (ec) { result.message = "Gagal memindahkan file (rename/copy): " + ec.message(); return result; }
        if (!sameFileContent(file.path, dest)) {
            error_code cleanup; fs::remove(dest, cleanup);
            result.message = "Salinan verifikasi gagal; file sumber dipertahankan.";
            return result;
        }
        fs::remove(file.path, ec);
        if (ec) {
            error_code cleanup; fs::remove(dest, cleanup);
            result.message = "Salinan berhasil tetapi sumber gagal dihapus; sumber dipertahankan: " + ec.message();
            return result;
        }
    }
    result.status = MoveStatus::Moved;
    result.record.destination = dest;
    return result;
}
