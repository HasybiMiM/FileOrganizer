#pragma once
#include <map>
#include <string>
#include "../FileInfo.hpp"

using namespace std;

enum class OrganizeMode { Extension, Date, Size };

class Classifier {
public:

    Classifier();

    string classify(const FileInfo& file, OrganizeMode mode) const;

    string classifyByExtension(const FileInfo& file) const;

    static string classifyByDate(const FileInfo& file);
    
    static string classifyBySize(const FileInfo& file);

    void setRule(const string& extension, const string& folder);

    const map<string, string>& rules() const { return rules_; }

private:
    map<string, string> rules_;
};