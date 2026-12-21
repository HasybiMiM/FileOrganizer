#include "Database.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <mysql.h>

struct Database::Impl {
    MYSQL* conn = nullptr;
};

namespace {
    string trim(const string& s) {
        const char* ws = " \t\r\n";
        const auto b = s.find_first_not_of(ws);
        if (b == string::npos) return "";
        const auto e = s.find_last_not_of(ws);
        return s.substr(b, e - b + 1);
    }

    string toLower(string s) {
        transform(s.begin(), s.end(), s.begin(),
                  [](unsigned char c) { return static_cast<char>(tolower(c)); });
        return s;
    }
}

Database::Database(DbConfig config) : impl_(new Impl), config_(move(config)) {}

Database::~Database() {
    if (impl_ && impl_->conn) mysql_close(impl_->conn);
}

bool Database::loadConfig(const filesystem::path& file, DbConfig& out) {
    ifstream in(file);
    if (!in) return false;

    string line;
    int lineNo = 0;
    while (getline(in, line)) {
        ++lineNo;
        if (lineNo == 1 && line.compare(0, 3, "\xEF\xBB\xBF") == 0) line.erase(0, 3);  // BOM
        line = trim(line);
        if (line.empty() || line[0] == '#') continue;

        const auto eq = line.find('=');
        if (eq == string::npos) continue;

        const string key = toLower(trim(line.substr(0, eq)));
        const string value = trim(line.substr(eq + 1));

        if (key == "host") out.host = value;
        else if (key == "user") out.user = value;
        else if (key == "password") out.password = value;
        else if (key == "database") out.database = value;
        else if (key == "port") {
            try { out.port = static_cast<unsigned>(stoul(value)); } catch (...) { }
        }
        else if (key == "retention_days") {
            try { const int v = stoi(value); if (v >= 0) out.retentionDays = v; } catch (...) { }
        }
        else if (key == "keep_undo_sessions") {
            try { const int v = stoi(value); if (v >= 1) out.keepUndoSessions = v; } catch (...) { }
        }
    }
    return true;
}

bool Database::connect() {
    if (impl_->conn) {
        mysql_close(impl_->conn);
        impl_->conn = nullptr;
    }

    MYSQL* c = mysql_init(nullptr);
    if (c == nullptr) {
        error_ = "gagal menginisialisasi MySQL";
        return false;
    }

    mysql_options(c, MYSQL_SET_CHARSET_NAME, "utf8mb4");

    // XAMPP lokal tidak punya SSL; Connector/C baru mewajibkannya secara bawaan.
    // Opsi ini khusus MariaDB Connector/C dan hanya wajar untuk server di komputer sendiri.
    char sslEnforce = 0;
    mysql_options(c, MYSQL_OPT_SSL_ENFORCE, &sslEnforce);
    char sslVerify = 0;
    mysql_options(c, MYSQL_OPT_SSL_VERIFY_SERVER_CERT, &sslVerify);

    if (mysql_real_connect(c, config_.host.c_str(), config_.user.c_str(),
                           config_.password.c_str(), config_.database.c_str(),
                           config_.port, nullptr, 0) == nullptr) {
        error_ = mysql_error(c);
        mysql_close(c);
        return false;
    }

    impl_->conn = c;
    error_.clear();
    return true;
}

bool Database::isConnected() const {
    return impl_ && impl_->conn != nullptr;
}

string Database::escape(const string& value) const {
    if (!isConnected()) {
        // Cadangan bila belum terhubung: minimal escape ' dan \ .
        string out;
        for (char ch : value) {
            if (ch == '\\' || ch == '\'') out += '\\';
            out += ch;
        }
        return out;
    }
    string out(value.size() * 2 + 1, '\0');
    const unsigned long n = mysql_real_escape_string(
        impl_->conn, &out[0], value.c_str(), static_cast<unsigned long>(value.size()));
    out.resize(n);
    return out;
}

bool Database::execute(const string& sql) {
    if (!isConnected()) {
        error_ = "belum terhubung ke database";
        return false;
    }
    if (mysql_real_query(impl_->conn, sql.c_str(), static_cast<unsigned long>(sql.size())) != 0) {
        error_ = mysql_error(impl_->conn);
        return false;
    }
    if (MYSQL_RES* res = mysql_store_result(impl_->conn)) mysql_free_result(res);
    return true;
}

bool Database::query(const string& sql, vector<vector<string>>& rows) {
    rows.clear();
    if (!isConnected()) {
        error_ = "belum terhubung ke database";
        return false;
    }
    if (mysql_real_query(impl_->conn, sql.c_str(), static_cast<unsigned long>(sql.size())) != 0) {
        error_ = mysql_error(impl_->conn);
        return false;
    }

    MYSQL_RES* res = mysql_store_result(impl_->conn);
    if (res == nullptr) {
        if (mysql_field_count(impl_->conn) == 0) return true;   // bukan SELECT
        error_ = mysql_error(impl_->conn);
        return false;
    }

    const unsigned fields = mysql_num_fields(res);
    while (MYSQL_ROW row = mysql_fetch_row(res)) {
        vector<string> r;
        r.reserve(fields);
        for (unsigned i = 0; i < fields; ++i) r.emplace_back(row[i] ? row[i] : "");
        rows.push_back(move(r));
    }
    mysql_free_result(res);
    return true;
}