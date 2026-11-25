#pragma once
#include <filesystem>
#include <string>
#include <vector>
#include "../Mover/Mover.hpp"

using namespace std;

struct logEntry {
    string sessionId;
    MoveRecord record;
};

class Logger {
public:
    explicit Logger(filesystem::path logFIle = "logs/history.log");

    static string newSessionId();

    bool append(const string& sessionId, const MoveRecord& record) const;

    vector<logEntry> readAll() const;

    vector<logEntry> lastSession() const;

    bool removeSession(const string& sessionId) const;

private:
    filesystem::path logFile_;
};