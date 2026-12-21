#pragma once

#include <filesystem>
#include <memory>
#include <string>
#include <vector>

using namespace std;

struct DbConfig {
    string host = "127.0.0.1";
    unsigned port = 3306;
    string user = "root";
    string password;
    string database = "cpp_database";

    // Pengaturan pembersihan riwayat (dibaca dari db.txt, bisa diubah kapan saja).
    int retentionDays = 30;       // 0 = riwayat tidak pernah dihapus
    int keepUndoSessions = 10;    // sesi aktif terbaru PER OS yang selalu dipertahankan
};

class Database {
public:
    explicit Database(DbConfig config);
    ~Database();
    Database(const Database&) = delete;
    Database& operator=(const Database&) = delete;

    // Membaca file "kunci = nilai" (host, port, user, password, database).
    // Mengembalikan false bila file tidak ada. Kunci yang tidak ditulis memakai nilai bawaan.
    static bool loadConfig(const filesystem::path& file, DbConfig& out);

    bool connect();
    bool isConnected() const;
    const string& lastError() const { return error_; }

    // Meng-escape string untuk dimasukkan ke SQL (aman dari ' dan \).
    string escape(const string& value) const;
    // escape + tanda kutip tunggal di kiri dan kanan.
    string quote(const string& value) const { return "'" + escape(value) + "'"; }

    // INSERT / UPDATE / DELETE.
    bool execute(const string& sql);
    // SELECT. Nilai NULL menjadi string kosong.
    bool query(const string& sql, vector<vector<string>>& rows);

private:
    struct Impl;
    unique_ptr<Impl> impl_;
    DbConfig config_;
    string error_;
};