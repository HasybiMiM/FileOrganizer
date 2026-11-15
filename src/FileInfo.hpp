#pragma once
#include <string>
#include <cstdint>
#include <filesystem>

using namespace std;

struct FileInfo{
    filesystem::path path;
    string name;
    string extension;
    uintmax_t size = 0;
    filesystem::file_time_type modifiedTime;
};