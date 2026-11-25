#pragma once
#include <filesystem>
#include <vector>
#include "../FileInfo.hpp"

using namespace std;
    
namespace fs = filesystem;

class Scanner {
public:
    static bool isValidFolder(const filesystem::path& folder);

    static vector<FileInfo> scan(const filesystem::path& folder, bool recursive = false);
};