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

// Keterangan satu sesi organisasi (dipakai Logger versi MySQL; file teks mengabaikannya).
struct SessionMeta {
    filesystem::path baseFolder;
    string mode = "Extension";     // Extension | Date | Size
    string policy = "Rename";      // Rename | Skip | Overwrite
    bool recursive = false;
};

// Hasil pembersihan riwayat lama (hanya relevan untuk mode MySQL).
struct PurgeResult {
    bool ok = true;
    int sessionsRemoved = 0;
    int effectiveDays = 0;     // retention_days yang benar-benar dipakai
    bool adjusted = false;     // true bila retention_days dinaikkan ke batas minimum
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

    // Bila diberi database yang terhubung, semua catatan memakai MySQL.
    // Tanpa itu, Logger tetap memakai file teks seperti sebelumnya.
    void useDatabase(shared_ptr<Database> db);
    bool usesDatabase() const { return db_ != nullptr; }

    // Dipanggil sekali di awal dan akhir sesi (tidak berefek pada mode file teks).
    void beginSession(const string& sessionId, const SessionMeta& meta) const;
    void finishSession(const string& sessionId, int moved, int skipped, int failed) const;

    bool append(const string& sessionId, const MoveRecord& record) const;

    // Catatan yang belum di-undo, urutan dari paling lama ke paling baru.
    // maxSessions > 0 membatasi ke sekian sesi terbaru. Mode MySQL hanya
    // menampilkan sesi dari OS yang sama dengan program yang sedang berjalan.
    vector<logEntry> readAll(int maxSessions = 0) const;
    vector<logEntry> lastSession() const;

    // Menandai/menghapus satu sesi dari riwayat aktif.
    bool removeSession(const string& sessionId) const;

    // Membersihkan sesi lama dari database (mode file teks: tidak melakukan apa-apa).
    //  - retentionDays 0       : tidak pernah menghapus
    //  - 0 < retentionDays < 7 : dinaikkan ke 7
    //  - keepUndoSessions      : sesi aktif terbaru per OS yang tidak pernah dihapus
    PurgeResult purgeOldSessions(int retentionDays, int keepUndoSessions) const;

    // Logika pemilihan sesi yang dihapus, dipisah supaya bisa diuji tanpa database.
    // rows: [session_id, os_type, jumlah_baris_aktif, umur_hari], urut dari TERBARU.
    static vector<string> sessionsToPurge(const vector<vector<string>>& rows,
                                          int effectiveDays, int keepPerOs);

private:
    filesystem::path logFile_;
    shared_ptr<Database> db_;
    mutable set<string> knownSessions_;   // sesi yang barisnya sudah ada di tabel sessions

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