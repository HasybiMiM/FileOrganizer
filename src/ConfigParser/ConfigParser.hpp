#pragma once

#include <filesystem>
#include <string>
#include <vector>
#include "../Classifier/Classifier.hpp"

using namespace std;

struct ConfigResult {
    bool fileFound = false;
    int loaded = 0;
    vector<string> errors;
};

class ConfigParser {
public:
    explicit ConfigParser(filesystem::path file = "../config/rules.txt");

    const filesystem::path& path() const { return file_; }

    ConfigResult load(Classifier& classifier) const;

    string addRule(const string& extension, const string& folder) const;

    string removeRule(const string& extension) const;

    static string normalizeExtension(const string& extension);

    static bool isValidFolderName(const string& name);

private:
    filesystem::path file_;
};