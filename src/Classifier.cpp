#include "Classifier.hpp"

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <initializer_list>

using namespace std;

Classifier::Classifier() {
    auto add = [this](const string& folder, initializer_list<const char*> exts) {
        for (const char* e : exts) rules_[e] = folder;
    };

    add("Images", {".jpg", ".png", ".gif", ".jpeg", ".bmp", ".tiff" , ".webp"});
    add("Documents", {".pdf", ".doc", ".docx", ".xls", ".xlsx", ".ppt", ".pptx", ".txt"});
    add("Videos", {".mp4", ".avi", ".mkv", ".mov", ".flv", ".wmv"});
    add("Audio", {".mp3", ".wav", ".flac", ".aac", ".ogg"});
    add("Archives", {".zip", ".rar", ".7z", ".tar", ".gz"});
    add("Code", {".cpp", ".h", ".hpp", ".py", ".java", ".js", ".html", ".css"});
}

string Classifier::classify(const FileInfo& file, OrganizeMode mode) const {
    switch (mode) {
        case OrganizeMode::Date: return classifyByDate(file);
        case OrganizeMode::Size: return classifyBySize(file);
        case OrganizeMode::Extension: break;
    }
    return classifyByExtension(file);
}

string Classifier::classifyByExtension(const FileInfo& file) const {
    auto it = rules_.find(file.extension);
    return it != rules_.end() ? it->second : "Others";
}

string Classifier::classifyByDate(const FileInfo& file) {
    using namespace std::chrono;
    namespace fs = filesystem;

    if (file.modifiedTime == fs::file_time_type::min()) return "Tanpa-tanggal";

    const auto sys = time_point_cast<system_clock::duration>(
        file.modifiedTime - fs::file_time_type::clock::now() + system_clock::now()
    );
    const time_t t = system_clock::to_time_t(sys);

    tm tm{};
#ifdef _WIN32
    if (localtime_s(&tm, &t) != 0) return "Tanpa-tanggal";
#else
    if (localtime_r(&t, %tm) == nullptr) return "Tanpa-tanggal";
#endif

    char buf[32];
    snprintf(buf, sizeof(buf), "%04d-%02d", tm.tm_year + 1900, tm.tm_mon + 1);
    return buf;
}

string Classifier::classifyBySize(const FileInfo& file) {
    constexpr uintmax_t MB = 1024 * 1024;

    if (file.size == static_cast<uintmax_t>(-1)) return "Tanpa-ukuran";

    if (file.size < 1 * MB) return "Kecil";
    if (file.size < 100 * MB) return "Sedang";
    return "Besar";
}

void Classifier::setRule(const string& extension, const string& folder) {
    rules_[extension] = folder;
}