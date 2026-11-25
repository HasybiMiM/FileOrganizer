#include "Scanner.hpp"

#include <algorithm>
#include <cctype>
#include <system_error>

using namespace std;

namespace fs = filesystem;

namespace {
    string toLower(string s) {
        transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(tolower(c)); });
        return s;
    }

    FileInfo makeInfo(const fs::directory_entry& entry) {
        error_code ec;
        FileInfo info;
        info.path = entry.path();
        info.name = entry.path().filename().string();
        info.extension = toLower(entry.path().extension().string());
        
        info.size = entry.file_size(ec);
        if (ec) info.size = static_cast<uintmax_t>(-1);

        info.modifiedTime = entry.last_write_time(ec);
        if (ec) info.modifiedTime = fs::file_time_type::min();
        return info;
    }
} // namespace

bool Scanner::isValidFolder(const fs::path& folder) {
    error_code ec;
    return fs::exists(folder, ec) && fs::is_directory(folder, ec);
}

vector<FileInfo> Scanner::scan(const fs::path& folder, bool recursive) {
    vector<FileInfo> files;
    error_code ec;

    auto handle = [&files](const fs::directory_entry& entry) {
        error_code e;
        if (entry.is_regular_file(e) && !e) {
            files.push_back(makeInfo(entry));
        }
    };

    if (recursive) {
        fs::recursive_directory_iterator it(
            folder, fs::directory_options::skip_permission_denied, ec),
            end;
        
        for (; !ec && it != end; it.increment(ec)) handle(*it);
    } else {
        fs::directory_iterator it(
            folder, fs::directory_options::skip_permission_denied, ec),
            end;
        
        for (; !ec && it != end; it.increment(ec)) handle(*it);
    }

    return files;
}