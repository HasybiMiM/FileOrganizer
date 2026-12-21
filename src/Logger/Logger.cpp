#include "Logger.hpp"

#include <chrono>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <map>
#include <sstream>
#include <system_error>
#include <utility>

#include "../Platform/Platform.hpp"

#ifdef USE_MYSQL
#include "../Database/Database.hpp"
#endif

using namespace std;

namespace fs = std::filesystem;

namespace {
    int toInt(const string& s, int fallback) {
        try { return stoi(s); } catch (...) { return fallback; }
    }

    // Menyisakan entri milik maxSessions sesi terbaru (urutan asli dipertahankan).
    vector<logEntry> keepLastSessions(vector<logEntry> entries, int maxSessions) {
        if (maxSessions <= 0) return entries;

        vector<string> order;
        set<string> seen;
        for (const auto& e : entries) {
            if (seen.insert(e.sessionId).second) order.push_back(e.sessionId);
        }
        if (static_cast<int>(order.size()) <= maxSessions) return entries;

        const set<string> keep(order.end() - maxSessions, order.end());
        vector<logEntry> out;
        for (auto& e : entries) {
            if (keep.count(e.sessionId)) out.push_back(move(e));
        }
        return out;
    }

#ifdef USE_MYSQL
    // Path disimpan di database sebagai UTF-8 (tabel memakai utf8mb4).
    string toUtf8(const fs::path& p) {
#if defined(__cpp_char8_t)
        const auto s = p.u8string();
        return string(s.begin(), s.end());
#else
        return p.u8string();
#endif
    }

    fs::path fromUtf8(const string& s) {
        return fs::u8path(s);
    }

    string inList(Database& db, const vector<string>& ids, size_t from, size_t to) {
        string list;
        for (size_t i = from; i < to; ++i) {
            if (i > from) list += ", ";
            list += db.quote(ids[i]);
        }
        return list;
    }
#endif
}

Logger::Logger(fs::path logFile) : logFile_(move(logFile)) { }

string Logger::newSessionId() {
    using namespace std::chrono;
    const auto now = system_clock::now();
    const time_t t = system_clock::to_time_t(now);
    const auto ms = duration_cast<milliseconds>(now.time_since_epoch()).count() % 1000;

    tm tm{};
    #ifdef _WIN32
        localtime_s(&tm, &t);
    #else
        localtime_r(&t, &tm);
    #endif

    ostringstream out;
    out << put_time(&tm, "%Y%m%d-%H%M%S") << '-'
        << setw(3) << setfill('0') << ms;
    return out.str();
}

string Logger::currentOs() {
    return detectOs();
}

void Logger::useDatabase(shared_ptr<Database> db) {
    db_ = move(db);
    knownSessions_.clear();
}

// ---------------------------------------------------------------------
// Antarmuka publik: pilih MySQL bila tersedia, jika tidak file teks
// ---------------------------------------------------------------------

void Logger::beginSession(const string& sessionId, const SessionMeta& meta) const {
#ifdef USE_MYSQL
    if (db_) {
        const string sql =
            "INSERT IGNORE INTO sessions (session_id, created_at, base_folder, mode, "
            "conflict_policy, os_type, is_recursive) VALUES (" +
            db_->quote(sessionId) + ", NOW(), " + db_->quote(toUtf8(meta.baseFolder)) + ", " +
            db_->quote(meta.mode) + ", " + db_->quote(meta.policy) + ", " +
            db_->quote(currentOs()) + ", " + (meta.recursive ? "1" : "0") + ")";
        if (db_->execute(sql)) knownSessions_.insert(sessionId);
    }
#else
    (void)sessionId; (void)meta;
#endif
}

void Logger::finishSession(const string& sessionId, int moved, int skipped, int failed) const {
#ifdef USE_MYSQL
    if (db_) {
        db_->execute("UPDATE sessions SET moved_count = " + to_string(moved) +
                     ", skipped_count = " + to_string(skipped) +
                     ", failed_count = " + to_string(failed) +
                     " WHERE session_id = " + db_->quote(sessionId));
    }
#else
    (void)sessionId; (void)moved; (void)skipped; (void)failed;
#endif
}

bool Logger::append(const string& sessionId, const MoveRecord& record) const {
#ifdef USE_MYSQL
    if (db_) return appendDb(sessionId, record);
#endif
    return appendText(sessionId, record);
}

vector<logEntry> Logger::readAll(int maxSessions) const {
#ifdef USE_MYSQL
    if (db_) return readAllDb(maxSessions);
#endif
    return keepLastSessions(readAllText(), maxSessions);
}

vector<logEntry> Logger::lastSession() const {
#ifdef USE_MYSQL
    if (db_) return lastSessionDb();
#endif
    vector<logEntry> all = readAllText();
    vector<logEntry> result;
    if (all.empty()) return result;

    const string last = all.back().sessionId;
    for (auto& e : all) {
        if (e.sessionId == last) result.push_back(move(e));
    }
    return result;
}

bool Logger::removeSession(const string& sessionId) const {
#ifdef USE_MYSQL
    if (db_) return removeSessionDb(sessionId);
#endif
    return removeSessionText(sessionId);
}

// ---------------------------------------------------------------------
// Pembersihan riwayat lama
// ---------------------------------------------------------------------

vector<string> Logger::sessionsToPurge(const vector<vector<string>>& rows,
                                       int effectiveDays, int keepPerOs) {
    vector<string> ids;
    if (effectiveDays <= 0) return ids;
    if (keepPerOs < 1) keepPerOs = 1;

    map<string, int> protectedPerOs;
    for (const auto& r : rows) {            // dari sesi terbaru ke terlama
        if (r.size() < 4) continue;
        const string& id = r[0];
        const string& os = r[1];
        const int activeRows = toInt(r[2], 0);
        const int ageDays = toInt(r[3], 0);

        // Sesi aktif (masih bisa di-undo) yang termasuk keepPerOs terbaru: tidak disentuh.
        if (activeRows > 0 && protectedPerOs[os] < keepPerOs) {
            ++protectedPerOs[os];
            continue;
        }
        if (ageDays > effectiveDays) ids.push_back(id);
    }
    return ids;
}

PurgeResult Logger::purgeOldSessions(int retentionDays, int keepUndoSessions) const {
    PurgeResult r;
    r.effectiveDays = retentionDays;
    if (retentionDays <= 0) return r;                       // 0 = tidak pernah menghapus

    if (retentionDays < kMinRetentionDays) {
        r.effectiveDays = kMinRetentionDays;
        r.adjusted = true;
    }

#ifdef USE_MYSQL
    if (!db_) return r;

    // Umur sesi dihitung dari aktivitas terakhirnya (dipindah atau di-undo),
    // supaya entri tambahan dari undo yang gagal sebagian tidak membuatnya cepat terhapus.
    vector<vector<string>> rows;
    const string sql =
        "SELECT s.session_id, s.os_type, "
        "COALESCE(SUM(m.move_id IS NOT NULL AND m.undone_at IS NULL), 0) AS active_rows, "
        "TIMESTAMPDIFF(DAY, GREATEST(s.created_at, "
        "COALESCE(MAX(m.moved_at), s.created_at), "
        "COALESCE(MAX(m.undone_at), s.created_at)), NOW()) AS age_days "
        "FROM sessions s LEFT JOIN moves m ON m.session_id = s.session_id "
        "GROUP BY s.session_id, s.os_type, s.created_at "
        "ORDER BY s.created_at DESC, s.session_id DESC";
    if (!db_->query(sql, rows)) {
        r.ok = false;
        r.error = db_->lastError();
        return r;
    }

    const vector<string> ids = sessionsToPurge(rows, r.effectiveDays, keepUndoSessions);

    // Menghapus baris sessions; baris moves ikut terhapus lewat ON DELETE CASCADE.
    const size_t chunk = 200;
    for (size_t i = 0; i < ids.size(); i += chunk) {
        const size_t to = min(ids.size(), i + chunk);
        if (!db_->execute("DELETE FROM sessions WHERE session_id IN (" +
                          inList(*db_, ids, i, to) + ")")) {
            r.ok = false;
            r.error = db_->lastError();
            return r;
        }
        r.sessionsRemoved += static_cast<int>(to - i);
    }
#else
    (void)keepUndoSessions;
#endif
    return r;
}

// ---------------------------------------------------------------------
// File teks
// ---------------------------------------------------------------------

bool Logger::appendText(const string& sessionId, const MoveRecord& record) const {
    error_code ec;
    if (logFile_.has_parent_path()) {
        fs::create_directories(logFile_.parent_path(), ec);
    }
    ofstream out(logFile_, ios::app);
    if (!out) return false;
    out << sessionId << '\t' << record.source.string() << '\t'
        << record.destination.string() << '\n';
    return static_cast<bool>(out);
}

vector<logEntry> Logger::readAllText() const {
    vector<logEntry> entries;
    ifstream in(logFile_);
    string line;
    while (getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();

        const auto t1 = line.find('\t');
        const auto t2 = (t1 == string::npos) ? string::npos : line.find('\t', t1 + 1);

        if (t1 == string::npos || t2 == string::npos) continue;

        logEntry e;
        e.sessionId = line.substr(0, t1);
        e.record.source = line.substr(t1 + 1, t2 - t1 - 1);
        e.record.destination = line.substr(t2 + 1);
        entries.push_back(move(e));
    }
    return entries;
}

// Menulis ke file sementara dulu, baru menggantikan log asli, supaya log
// tidak rusak bila program mati di tengah penulisan.
bool Logger::removeSessionText(const string& sessionId) const {
    const vector<logEntry> all = readAllText();
    const fs::path tmp = fs::path(logFile_.string() + ".tmp");

    {
        ofstream out(tmp, ios::trunc);
        if (!out) return false;
        for (const auto& e : all) {
            if (e.sessionId == sessionId) continue;
            out << e.sessionId << '\t' << e.record.source.string() << '\t'
                << e.record.destination.string() << '\n';
        }
        if (!out) return false;
    }

    error_code ec;
    fs::rename(tmp, logFile_, ec);
    if (ec) {
        // Sebagian implementasi Windows menolak rename ke file yang sudah ada.
        ec.clear();
        fs::copy_file(tmp, logFile_, fs::copy_options::overwrite_existing, ec);
        error_code ignore;
        fs::remove(tmp, ignore);
        return !ec;
    }
    return true;
}

// ---------------------------------------------------------------------
// MySQL
// ---------------------------------------------------------------------
#ifdef USE_MYSQL

// Tabel moves punya foreign key ke sessions, jadi barisnya harus ada dulu.
void Logger::ensureSessionRow(const string& sessionId, const MoveRecord& record) const {
    if (knownSessions_.count(sessionId)) return;

    // Folder dasar = dua tingkat di atas file tujuan (base/kategori/nama).
    const fs::path base = record.destination.parent_path().parent_path();
    const string sql =
        "INSERT IGNORE INTO sessions (session_id, created_at, base_folder, mode, "
        "conflict_policy, os_type, is_recursive) VALUES (" +
        db_->quote(sessionId) + ", NOW(), " + db_->quote(toUtf8(base)) +
        ", 'Extension', 'Rename', " + db_->quote(currentOs()) + ", 0)";
    if (db_->execute(sql)) knownSessions_.insert(sessionId);
}

bool Logger::appendDb(const string& sessionId, const MoveRecord& record) const {
    ensureSessionRow(sessionId, record);

    error_code ec;
    const uintmax_t size = fs::file_size(record.destination, ec);
    const string sizeSql = ec ? "NULL" : to_string(size);
    const string category = toUtf8(record.destination.parent_path().filename());

    const string sql =
        "INSERT INTO moves (session_id, source_path, destination_path, category, "
        "file_size, moved_at) VALUES (" +
        db_->quote(sessionId) + ", " + db_->quote(toUtf8(record.source)) + ", " +
        db_->quote(toUtf8(record.destination)) + ", " + db_->quote(category) + ", " +
        sizeSql + ", NOW())";
    return db_->execute(sql);
}

// Hanya sesi dari OS yang sama: path Windows (C:\...) tidak berarti di Linux, dan sebaliknya.
vector<logEntry> Logger::readAllDb(int maxSessions) const {
    vector<logEntry> entries;
    vector<vector<string>> rows;

    string idsSql =
        "SELECT DISTINCT m.session_id FROM moves m "
        "JOIN sessions s ON s.session_id = m.session_id "
        "WHERE m.undone_at IS NULL AND s.os_type = " + db_->quote(currentOs()) +
        " ORDER BY m.session_id DESC";
    if (maxSessions > 0) idsSql += " LIMIT " + to_string(maxSessions);

    if (!db_->query(idsSql, rows) || rows.empty()) return entries;

    vector<string> ids;
    for (const auto& r : rows) ids.push_back(r[0]);

    if (!db_->query("SELECT session_id, source_path, destination_path FROM moves "
                    "WHERE undone_at IS NULL AND session_id IN (" +
                    inList(*db_, ids, 0, ids.size()) + ") ORDER BY move_id", rows)) {
        return entries;
    }
    for (const auto& r : rows) {
        logEntry e;
        e.sessionId = r[0];
        e.record.source = fromUtf8(r[1]);
        e.record.destination = fromUtf8(r[2]);
        entries.push_back(move(e));
    }
    return entries;
}

// Urutan paling lama ke paling baru, sama seperti versi file teks
// (Undo memprosesnya dari belakang). Hanya sesi dari OS yang sama.
vector<logEntry> Logger::lastSessionDb() const {
    vector<logEntry> entries;
    vector<vector<string>> rows;

    if (!db_->query("SELECT m.session_id FROM moves m "
                    "JOIN sessions s ON s.session_id = m.session_id "
                    "WHERE m.undone_at IS NULL AND s.os_type = " + db_->quote(currentOs()) +
                    " ORDER BY m.move_id DESC LIMIT 1", rows) || rows.empty()) {
        return entries;
    }
    const string last = rows[0][0];

    if (!db_->query("SELECT session_id, source_path, destination_path FROM moves "
                    "WHERE undone_at IS NULL AND session_id = " + db_->quote(last) +
                    " ORDER BY move_id", rows)) {
        return entries;
    }
    for (const auto& r : rows) {
        logEntry e;
        e.sessionId = r[0];
        e.record.source = fromUtf8(r[1]);
        e.record.destination = fromUtf8(r[2]);
        entries.push_back(move(e));
    }
    return entries;
}

// Baris tidak dihapus, hanya ditandai sudah di-undo.
bool Logger::removeSessionDb(const string& sessionId) const {
    return db_->execute("UPDATE moves SET undone_at = NOW() WHERE session_id = " +
                        db_->quote(sessionId) + " AND undone_at IS NULL");
}

#else   // tanpa MySQL: fungsi ini tidak pernah dipanggil

void Logger::ensureSessionRow(const string&, const MoveRecord&) const { }
bool Logger::appendDb(const string&, const MoveRecord&) const { return false; }
vector<logEntry> Logger::readAllDb(int) const { return {}; }
vector<logEntry> Logger::lastSessionDb() const { return {}; }
bool Logger::removeSessionDb(const string&) const { return false; }

#endif