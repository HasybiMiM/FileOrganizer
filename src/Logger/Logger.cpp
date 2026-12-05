#include "Logger.hpp"

#include <chrono>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <system_error>
#include <utility>

#ifdef USE_MYSQL
#include "../Database/Database.hpp"
#endif

using namespace std;

namespace fs = std::filesystem;

#ifdef USE_MYSQL
namespace {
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
}
#endif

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

void Logger::useDatabase(shared_ptr<Database> db) {
    db_ = move(db);
    knownSessions_.clear();
}

// ---------------------------------------------------------------------
// Antarmuka publik: pilih MySQL bila tersedia, jika tidak file teks

void Logger::beginSession(const string& sessionId, const SessionMeta& meta) const {
#ifdef USE_MYSQL
    if (db_) {
        const string sql =
            "INSERT IGNORE INTO sessions (session_id, created_at, base_folder, mode, "
            "conflict_policy, is_recursive) VALUES (" +
            db_->quote(sessionId) + ", NOW(), " + db_->quote(toUtf8(meta.baseFolder)) + ", " +
            db_->quote(meta.mode) + ", " + db_->quote(meta.policy) + ", " +
            (meta.recursive ? "1" : "0") + ")";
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

vector<logEntry> Logger::readAll() const {
#ifdef USE_MYSQL
    if (db_) return readAllDb();
#endif
    return readAllText();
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
// File teks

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
#ifdef USE_MYSQL

// Tabel moves punya foreign key ke sessions, jadi barisnya harus ada dulu.
void Logger::ensureSessionRow(const string& sessionId, const MoveRecord& record) const {
    if (knownSessions_.count(sessionId)) return;

    // Folder dasar = dua tingkat di atas file tujuan (base/kategori/nama).
    const fs::path base = record.destination.parent_path().parent_path();
    const string sql =
        "INSERT IGNORE INTO sessions (session_id, created_at, base_folder, mode, "
        "conflict_policy, is_recursive) VALUES (" +
        db_->quote(sessionId) + ", NOW(), " + db_->quote(toUtf8(base)) +
        ", 'Extension', 'Rename', 0)";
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

vector<logEntry> Logger::readAllDb() const {
    vector<logEntry> entries;
    vector<vector<string>> rows;
    if (!db_->query("SELECT session_id, source_path, destination_path FROM moves "
                    "WHERE undone_at IS NULL ORDER BY move_id", rows)) {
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

vector<logEntry> Logger::lastSessionDb() const {
    vector<logEntry> entries;
    vector<vector<string>> rows;

    if (!db_->query("SELECT session_id FROM moves WHERE undone_at IS NULL "
                    "ORDER BY move_id DESC LIMIT 1", rows) || rows.empty()) {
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

#else

void Logger::ensureSessionRow(const string&, const MoveRecord&) const { }
bool Logger::appendDb(const string&, const MoveRecord&) const { return false; }
vector<logEntry> Logger::readAllDb() const { return {}; }
vector<logEntry> Logger::lastSessionDb() const { return {}; }
bool Logger::removeSessionDb(const string&) const { return false; }

#endif