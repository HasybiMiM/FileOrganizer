#pragma once
#include <filesystem>
#include <string>
#include <vector>
#include <set>
#include <memory>
#include "../Mover/Mover.hpp"

using namespace std;

class Database;

struct logEntry {
    string sessionId;
    MoveRecord record;
};

struct SessionMeta {
    filesystem::path baseFolder;
    string mode = "Extension";
    string policy = "Rename";
    bool recursive = false;
};

class Logger {
public:
    explicit Logger(filesystem::path logFIle = "logs/history.log");

    static string newSessionId();

    void useDatabase(shared_ptr<Database> db);
    bool useDatabase() const { return db_ != nullptr; }

    void beginSession(const string& sessionId, const SessionMeta& meta) const;
    void finishSession(const string& sessionId, int moved, int skipped, int failed) const;

    bool append(const string& sessionId, const MoveRecord& record) const;

    vector<logEntry> readAll() const;

    vector<logEntry> lastSession() const;

    bool removeSession(const string& sessionId) const;

private:
    filesystem::path logFile_;
    shared_ptr<Database> db_;
    mutable set<string> knownSessions_;

    bool appendText(const string& sessionId, const MoveRecord& record) const;
    vector <logEntry> readAllText() const;
    bool removeSessionText(const string& sessionId) const;
    
    void ensureSessionRow(const string& sessionId, const MoveRecord& record) const;
    bool appendDb(const string& sessionId, const MoveRecord& record) const;
    vector<logEntry> readAllDb() const;
    vector<logEntry> lastSessionDb() const;
    bool removeSessionDb(const string& sessionId) const;
};