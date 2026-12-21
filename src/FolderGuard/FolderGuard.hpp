#pragma once
#include <filesystem>
#include <string>

using namespace std;
// Resolusi tujuan khusus (@Pictures, @Documents, dst.) dan pemeriksaan keamanan path.
class FolderGuard {
public:
    static bool isSpecialTarget(const std::string& value);

    static filesystem::path resolveToken(const string& value, string* error = nullptr);
    
    static bool isSafeDestination(const filesystem::path& destination, string* error = nullptr);
};
