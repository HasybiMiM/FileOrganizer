#pragma once
#include <filesystem>
#include <string>
#include "../FileInfo.hpp"

using namespace std;

enum class ConflictPolicy { Rename , Skip , Overwrite };
enum class MoveStatus { Moved , Skipped , Failed };

struct MoveRecord {
    filesystem::path source;
    filesystem::path destination;
};

struct MoveResult {
    MoveStatus status = MoveStatus::Failed;
    MoveRecord record;
    string message;
};

class Mover {
   
public:
    static MoveResult moveToCategory(const FileInfo& file, const filesystem::path& baseFolder, const string& category, ConflictPolicy policy);
    static MoveResult moveToDirectory(const FileInfo& file, const filesystem::path& destinationDirectory, ConflictPolicy policy);
    static filesystem::path uniquePath(const filesystem::path& target);

};