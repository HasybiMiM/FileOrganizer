#pragma once
// Deteksi jenis sistem operasi saat kompilasi.
// Android dicek lebih dulu karena Android juga mendefinisikan __linux__.
#include <string>

inline std::string detectOs() {
#if defined(__ANDROID__)
    return "Android";
#elif defined(_WIN32)
    return "Windows";
#elif defined(__APPLE__)
    return "macOS";
#elif defined(__linux__)
    return "Linux";
#else
    return "Unknown";
#endif
}