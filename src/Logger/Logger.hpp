#pragma once
#include <filesystem>
#include <memory>
#include <set>
#include <string>
#include <vector>
#include "../Mover/Mover.hpp"

using namespace std;

class Database;

struct logEntry {
    string sessionId;
    MoveRecord record;
};

struct SessionMeta {
    filesystem::path baseFolder;
    string mode = "Extension";     // Extension | Date | Size
    string policy = "Rename";      // Rename | Skip | Overwrite
    bool recursive = false;
};

struct PurgeResult {
    bool ok = true;
    int sessionsRemoved = 0;
    int effectiveDays = 0;
    bool adjusted = false;
    string error;
};

class Logger {
public:
    // retention_days di bawah ini (dan di atas 0) otomatis dinaikkan ke nilai ini.
    static constexpr int kMinRetentionDays = 7;

    explicit Logger(filesystem::path logFile = "logs/history.log");

    static string newSessionId();

    // Jenis OS saat program dibangun: Windows, Linux, macOS, Android, atau Unknown.
    static string currentOs();

    void useDatabase(shared_ptr<Database> db);
    bool usesDatabase() const { return db_ != nullptr; }

    // Dipanggil sekali di awal dan akhir sesi (tidak berefek pada mode file teks).
    void beginSession(const string& sessionId, const SessionMeta& meta) const;
    void finishSession(const string& sessionId, int moved, int skipped, int failed) const;

    bool append(const string& sessionId, const MoveRecord& record) const;

    vector<logEntry> readAll(int maxSessions = 0) const;
    vector<logEntry> lastSession() const;

    // Menandai/menghapus satu sesi dari riwayat aktif.
    bool removeSession(const string& sessionId) const;


    PurgeResult purgeOldSessions(int retentionDays, int keepUndoSessions) const;

    static vector<string> sessionsToPurge(const vector<vector<string>>& rows, int effectiveDays, int keepPerOs);

private:
    filesystem::path logFile_;
    shared_ptr<Database> db_;
    mutable set<string> knownSessions_;

    // file teks
    bool appendText(const string& sessionId, const MoveRecord& record) const;
    vector<logEntry> readAllText() const;
    bool removeSessionText(const string& sessionId) const;

    // MySQL (hanya berfungsi bila USE_MYSQL aktif)
    void ensureSessionRow(const string& sessionId, const MoveRecord& record) const;
    bool appendDb(const string& sessionId, const MoveRecord& record) const;
    vector<logEntry> readAllDb(int maxSessions) const;
    vector<logEntry> lastSessionDb() const;
    bool removeSessionDb(const string& sessionId) const;
};