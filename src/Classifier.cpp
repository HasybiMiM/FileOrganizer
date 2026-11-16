#include "Classifier.hpp"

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

string Classifier::classifyByExtension(const FileInfo& file) const {
    auto it = rules_.find(file.extension);
    return it != rules_.end() ? it->second : "Others";
}

void Classifier::setRule(const string& extension, const string& folder) {
    rules_[extension] = folder;
}