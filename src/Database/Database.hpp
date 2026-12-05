#pragma once

#include <filesystem>
#include <string>
#include <memory>
#include <vector>

using namespace std;

struct DbConfig {
    string host = "127.0.0.1";
    unsigned port = 3306;
    string user = "root";
    string password;
    string database = "cpp_database";
};

class Database {
public:
    explicit Database(DbConfig config);
    ~Database();
    Database(const Database&) = delete;
    Database& operator=(const Database&) = delete;

    static bool loadConfig(const filesystem::path& file, DbConfig& out);  

    bool connect();
    bool isConnected() const;
    const string& lastError() const { return error_; }

    string escape(const string& value) const;
    string quote(const string& value) const { return "'" + escape(value) + "'"; }

    bool execute(const string& sql);
    bool query(const string& sql, vector<vector<string>>& rows);

private:
    struct Impl;
    unique_ptr<Impl> impl_;
    DbConfig config_;
    string error_;
};