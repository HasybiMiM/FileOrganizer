#pragma once
#include <map>
#include <string>
#include "FileInfo.hpp"

using namespace std;

class Classifier {
public:

    Classifier();

    string classifyByExtension(const FileInfo& fileInfo) const;

    void setRule(const string& extension, const string& folder);

    private:
    map<string, string> rules_;
};