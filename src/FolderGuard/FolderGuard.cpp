#ifdef _WIN32
    #ifndef NOMINMAX
        #define NOMINMAX
    #endif

    #include <windows.h>
    #include <shlobj.h>
#endif

#include "FolderGuard.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <fstream>
#include <string>
#include <vector>

using namespace std;
namespace fs = std::filesystem;

namespace
{
    // Mengambil nilai environment variable.
    string getEnv(const char* key)
    {
        const char* value = getenv(key);
        return value ? value : "";
    }

    // Mengambil direktori utama pengguna.
    fs::path getHomePath()
    {
#ifdef _WIN32
        const string home = getEnv("USERPROFILE");
#else
        const string home = getEnv("HOME");
#endif
        return home.empty() ? fs::path{} : fs::u8path(home);
    }

    string toLower(string value)
    {
        transform(value.begin(), value.end(), value.begin(),
            [](unsigned char c) { return static_cast<char>(tolower(c)); });
        return value;
    }

    // Menentukan lokasi Pictures, Documents, Downloads, Music, atau Videos.
    fs::path getUserDirectory(const string& token)
    {
        const fs::path home = getHomePath();
        if (home.empty()) return {};

#ifdef _WIN32
        const KNOWNFOLDERID* folderId = &FOLDERID_Pictures;
        if (token == "Documents")      folderId = &FOLDERID_Documents;
        else if (token == "Downloads") folderId = &FOLDERID_Downloads;
        else if (token == "Music")     folderId = &FOLDERID_Music;
        else if (token == "Videos")    folderId = &FOLDERID_Videos;

        PWSTR rawPath = nullptr;
        if (SUCCEEDED(SHGetKnownFolderPath(*folderId, KF_FLAG_DEFAULT,
                                          nullptr, &rawPath)) && rawPath)
        {
            fs::path result(rawPath);
            CoTaskMemFree(rawPath);
            return result;
        }
        if (rawPath) CoTaskMemFree(rawPath);
        return home / (token == "Downloads" ? "Downloads" : token);

#elif defined(__ANDROID__)
        fs::path shared = "/storage/emulated/0";
        if (!fs::exists(shared)) shared = home / "storage" / "shared";
        if (token == "Downloads") return shared / "Download";
        if (token == "Videos") return shared / "Movies";
        return shared / token;

#else
        fs::path fallback = home / token;
        if (token == "Downloads") fallback = home / "Downloads";

        const fs::path configPath = home / ".config" / "user-dirs.dirs";
        ifstream input(configPath);
        string key = "XDG_" + (token == "Videos" ? string("VIDEOS") : toLower(token));
        transform(key.begin(), key.end(), key.begin(),
            [](unsigned char c) { return static_cast<char>(toupper(c)); });
        key += "_DIR=";

        string line;
        while (getline(input, line))
        {
            if (line.rfind(key, 0) != 0) continue;
            string value = line.substr(key.size());
            if (value.size() >= 2 && value.front() == '"' && value.back() == '"')
                value = value.substr(1, value.size() - 2);

            const string marker = "$HOME";
            if (value.rfind(marker, 0) == 0)
                value.replace(0, marker.size(), home.string());
            if (!value.empty()) return fs::u8path(value);
        }
        return fallback;
#endif
    }

    // Memastikan child berada di dalam parent.
    bool isWithin(const fs::path& child, const fs::path& parent)
    {
        auto c = child.begin();
        auto p = parent.begin();
        for (; p != parent.end(); ++p, ++c)
        {
            if (c == child.end()) return false;
            string left = c->u8string(), right = p->u8string();
#ifdef _WIN32
            left = toLower(left);
            right = toLower(right);
#endif
            if (left != right) return false;
        }
        return true;
    }
}

// ============================================================
// FolderGuard
// ============================================================

bool FolderGuard::isSpecialTarget(const string& value)
{
    return !value.empty() && value[0] == '@';
}

// Mengubah token seperti @Pictures atau @Pictures/Hasil Uji menjadi path.
fs::path FolderGuard::resolveToken(const string& value, string* error)
{
    auto fail = [&](const string& message) -> fs::path
    {
        if (error) *error = message;
        return {};
    };

    if (!isSpecialTarget(value)) return fs::path(value);

    const size_t slash = value.find('/');
    const string token = value.substr(1, slash == string::npos ? string::npos : slash - 1);
    static const vector<string> allowed = {
        "Pictures", "Documents", "Downloads", "Music", "Videos"
    };

    if (find(allowed.begin(), allowed.end(), token) == allowed.end())
        return fail("token tujuan tidak dikenal: " + token);

    fs::path base = getUserDirectory(token);
    if (base.empty()) return fail("folder pengguna untuk @" + token + " tidak dapat ditentukan");
    base = fs::absolute(base).lexically_normal();

    fs::path result = base;
    if (slash != string::npos)
    {
        const fs::path relative = fs::u8path(value.substr(slash + 1));
        if (relative.empty() || relative.is_absolute())
            return fail("subfolder token tidak valid");
        for (const auto& part : relative)
            if (part == ".." || part == ".")
                return fail("subfolder tidak boleh memakai '.' atau '..'");
        result /= relative;
    }

    result = result.lexically_normal();
    if (!isWithin(result, base)) return fail("tujuan keluar dari folder token");

    error_code ec;
    const fs::path canonicalBase = fs::weakly_canonical(base, ec);
    if (!ec)
    {
        const fs::path canonicalResult = fs::weakly_canonical(result, ec);
        if (!ec && !isWithin(canonicalResult, canonicalBase))
            return fail("tujuan melewati symlink dan keluar dari folder token");
    }

    string safetyError;
    if (!isSafeDestination(result, &safetyError)) return fail(safetyError);
    return result;
}

// Menolak path kosong, root sistem, dan direktori sistem yang dilindungi.
bool FolderGuard::isSafeDestination(const fs::path& destination, string* error)
{
    auto fail = [&](const string& message)
    {
        if (error) *error = message;
        return false;
    };

    if (destination.empty()) return fail("path tujuan kosong");

    error_code ec;
    fs::path absolute = fs::absolute(destination, ec).lexically_normal();
    if (ec) return fail("path tujuan tidak dapat dinormalisasi: " + ec.message());

    fs::path canonical = fs::weakly_canonical(absolute, ec);
    if (ec) canonical = absolute;
    if (canonical == canonical.root_path()) return fail("root sistem tidak boleh menjadi tujuan");

    vector<fs::path> protectedPaths;
#ifdef _WIN32
    for (const char* key : {"SystemRoot", "ProgramFiles", "ProgramFiles(x86)", "ProgramData", "WINDIR"})
    {
        const string value = getEnv(key);
        if (!value.empty()) protectedPaths.push_back(fs::u8path(value));
    }
    protectedPaths.insert(protectedPaths.end(), {
        "C:/Windows", "C:/Program Files", "C:/Program Files (x86)"
    });
#else
    protectedPaths.insert(protectedPaths.end(), {
        "/bin", "/boot", "/dev", "/etc", "/lib", "/lib64", "/proc",
        "/run", "/sbin", "/sys", "/usr", "/var", "/System", "/Library"
    });
#endif

    for (const auto& item : protectedPaths)
    {
        fs::path protectedPath = fs::weakly_canonical(item, ec);
        if (ec)
        {
            ec.clear();
            protectedPath = item.lexically_normal();
        }
        if (isWithin(canonical, protectedPath))
            return fail("tujuan berada di dalam folder sistem: " + protectedPath.string());
    }

    const fs::path home = getHomePath();
    if (!home.empty())
    {
        fs::path normalizedHome = fs::weakly_canonical(home, ec);
        if (ec) normalizedHome = home.lexically_normal();
        if (canonical == normalizedHome)
            return fail("folder utama pengguna tidak boleh menjadi tujuan langsung");
    }

    return true;
}
