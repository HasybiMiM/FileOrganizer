// Tes koneksi MySQL/MariaDB (XAMPP).
// Pemakaian: db_test [host] [user] [password] [database] [port]
// Bawaan   : 127.0.0.1 root "" cpp_database 3306
#include <iostream>
#include <string>
#include <mysql.h>

int main(int argc, char* argv[]) {
    const std::string host = argc > 1 ? argv[1] : "127.0.0.1";
    const std::string user = argc > 2 ? argv[2] : "root";
    const std::string pass = argc > 3 ? argv[3] : "";
    const std::string db   = argc > 4 ? argv[4] : "cpp_database";
    const unsigned port    = argc > 5 ? static_cast<unsigned>(std::stoi(argv[5])) : 3306;

    MYSQL* conn = mysql_init(nullptr);
    if (conn == nullptr) {
        std::cerr << "Gagal menginisialisasi MySQL\n";
        return 1;
    }

    mysql_options(conn, MYSQL_SET_CHARSET_NAME, "utf8mb4");

    // XAMPP lokal tidak punya SSL: matikan kewajiban SSL dan verifikasi sertifikat
    my_bool ssl_enforce = 0;
    mysql_options(conn, MYSQL_OPT_SSL_ENFORCE, &ssl_enforce);
    my_bool ssl_verify = 0;
    mysql_options(conn, MYSQL_OPT_SSL_VERIFY_SERVER_CERT, &ssl_verify);

    std::cout << "Client library: " << mysql_get_client_info() << "\n";
    std::cout << "Menghubungkan ke " << user << "@" << host << ":" << port
              << " database '" << db << "' ...\n";

    if (mysql_real_connect(conn, host.c_str(), user.c_str(), pass.c_str(),
                           db.c_str(), port, nullptr, 0) == nullptr) {
        std::cerr << "[GAGAL] Error " << mysql_errno(conn) << ": " << mysql_error(conn) << "\n";
        switch (mysql_errno(conn)) {
            case 2003: std::cerr << "  -> Server tidak bisa dihubungi. Start MySQL di XAMPP, cek port.\n"; break;
            case 2026: std::cerr << "  -> Masalah TLS/SSL. Cek opsi SSL di atas.\n"; break;
            case 1045: std::cerr << "  -> User/password salah.\n"; break;
            case 1049: std::cerr << "  -> Database belum ada. Buat/impor dulu di phpMyAdmin.\n"; break;
            default: break;
        }
        mysql_close(conn);
        return 1;
    }

    std::cout << "[OK] Koneksi berhasil. Versi server: " << mysql_get_server_info(conn) << "\n";

    if (mysql_query(conn, "SELECT 1")) {
        std::cerr << "[GAGAL] Query: " << mysql_error(conn) << "\n";
        mysql_close(conn);
        return 1;
    }
    if (MYSQL_RES* r = mysql_store_result(conn)) mysql_free_result(r);
    std::cout << "[OK] Query SELECT 1 berhasil.\n";

    if (mysql_query(conn, "SHOW TABLES") == 0) {
        MYSQL_RES* res = mysql_store_result(conn);
        if (res) {
            std::cout << "Tabel di '" << db << "' (" << mysql_num_rows(res) << "):\n";
            while (MYSQL_ROW row = mysql_fetch_row(res)) std::cout << "  - " << row[0] << "\n";
            mysql_free_result(res);
        }
    }

    mysql_close(conn);
    return 0;
}