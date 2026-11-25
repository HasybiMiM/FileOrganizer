#include "Mover.hpp"

#include <system_error>

using namespace std;

namespace fs = std::filesystem;

fs::path Mover::uniquePath(const fs::path& target) {
    error_code ec;
    if (!fs::exists(target, ec)) return target;

    const fs::path dir = target.parent_path();
    const string stem = target.stem().string();
    const string ext = target.extension().string();

    for (int n = 1;; ++n) {
        fs::path candidate = dir / (stem + " (" + to_string(n) + ")" + ext);
        if (!fs::exists(candidate, ec)) return candidate;
    }
}

MoveResult Mover::moveToCategory(const FileInfo& file, const fs::path& baseFolder, const string& category, ConflictPolicy policy) {
    MoveResult result;
    result.record.source = file.path;

    const fs::path destDir = baseFolder / category;
    error_code ec;

    if (fs::exists(destDir, ec) && fs::equivalent(file.path.parent_path(), destDir, ec) && !ec) {
        result.status = MoveStatus::Skipped;
        result.message = "Sudah berada di folder tujuan.";
        return result;
    }
    ec.clear();

    fs::create_directories(destDir, ec);
    if (ec) {
        result.message = "Gagal membuat folder: " + ec.message();
        return result;
    }

    fs::path dest = destDir / file.name;
    if (fs::exists(dest, ec)) {
        switch (policy) {
            case ConflictPolicy::Rename:
                dest = uniquePath(dest);
                break;
            case ConflictPolicy::Skip:
                result.status = MoveStatus::Skipped;
                result.message = "File sudah ada di folder tujuan.";
                return result;
            case ConflictPolicy::Overwrite:
                fs::remove(dest, ec);
                if (ec) {
                    result.message = "Gagal menimpa file lama: " + ec.message();
                    return result;
                }
                break;
        }
    }

    fs::rename(file.path, dest, ec);
    if (ec) {
        result.message = "Gagal memindahkan file: " + ec.message();
        return result;
    }

    result.status = MoveStatus::Moved;
    result.record.destination = dest;
    return result;
}
