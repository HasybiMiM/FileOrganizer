// Tes baca/tulis ke database cpp_database (tabel sessions & moves).
// Data uji memakai session_id "TEST-<waktu>" dan dihapus lagi di akhir,
// jadi data contoh dari file_organizer_mysql.sql tidak tersentuh.
// Pemakaian: db_crud_test [host] [user] [password] [database] [port]
#include <ctime>
#include <iostream>
#include <string>
#include <mysql.h>

static MYSQL* conn = nullptr;
static int failures = 0;

// Escape string supaya aman dimasukkan ke SQL (path bisa memuat ' dan \).
static std::string esc(const std::string& s) {
    std::string out(s.size() * 2 + 1, '\0');
    const unsigned long n = mysql_real_escape_string(conn, &out[0], s.c_str(),
                                                     static_cast<unsigned long>(s.size()));
    out.resize(n);
    return out;
}

static bool run(const std::string& label, const std::string& sql) {
    if (mysql_query(conn, sql.c_str()) != 0) {
        std::cerr << "[GAGAL] " << label << ": " << mysql_error(conn) << "\n";
        ++failures;
        return false;
    }
    std::cout << "[OK] " << label << "\n";
    return true;
}

// Jalankan SELECT, cetak barisnya, kembalikan jumlah baris (-1 bila gagal).
static long show(const std::string& label, const std::string& sql) {
    if (mysql_query(conn, sql.c_str()) != 0) {
        std::cerr << "[GAGAL] " << label << ": " << mysql_error(conn) << "\n";
        ++failures;
        return -1;
    }
    MYSQL_RES* res = mysql_store_result(conn);
    if (res == nullptr) {
        std::cerr << "[GAGAL] " << label << ": tidak ada hasil\n";
        ++failures;
        return -1;
    }
    const unsigned fields = mysql_num_fields(res);
    const long rows = static_cast<long>(mysql_num_rows(res));
    std::cout << "[OK] " << label << " (" << rows << " baris)\n";
    while (MYSQL_ROW row = mysql_fetch_row(res)) {
        std::cout << "     ";
        for (unsigned i = 0; i < fields; ++i) {
            std::cout << (row[i] ? row[i] : "NULL") << (i + 1 < fields ? " | " : "");
        }
        std::cout << "\n";
    }
    mysql_free_result(res);
    return rows;
}

static void expect(const std::string& what, long actual, long expected) {
    if (actual == expected) {
        std::cout << "     -> sesuai: " << what << " = " << expected << "\n";
    } else {
        std::cerr << "     -> TIDAK SESUAI: " << what << " = " << actual
                  << " (seharusnya " << expected << ")\n";
        ++failures;
    }
}

int main(int argc, char* argv[]) {
    const std::string host = argc > 1 ? argv[1] : "127.0.0.1";
    const std::string user = argc > 2 ? argv[2] : "root";
    const std::string pass = argc > 3 ? argv[3] : "";
    const std::string db   = argc > 4 ? argv[4] : "cpp_database";
    const unsigned port    = argc > 5 ? static_cast<unsigned>(std::stoi(argv[5])) : 3306;

    conn = mysql_init(nullptr);
    if (conn == nullptr) {
        std::cerr << "Gagal menginisialisasi MySQL\n";
        return 1;
    }
    mysql_options(conn, MYSQL_SET_CHARSET_NAME, "utf8mb4");
    my_bool ssl_enforce = 0;
    mysql_options(conn, MYSQL_OPT_SSL_ENFORCE, &ssl_enforce);
    my_bool ssl_verify = 0;
    mysql_options(conn, MYSQL_OPT_SSL_VERIFY_SERVER_CERT, &ssl_verify);

    if (mysql_real_connect(conn, host.c_str(), user.c_str(), pass.c_str(),
                           db.c_str(), port, nullptr, 0) == nullptr) {
        std::cerr << "[GAGAL] Koneksi: " << mysql_error(conn) << "\n";
        mysql_close(conn);
        return 1;
    }
    std::cout << "Terhubung ke " << db << ".\n\n";

    const std::string sid = "TEST-" + std::to_string(static_cast<long long>(std::time(nullptr)));

    // 1. Tabel dan view harus ada
    std::cout << "== 1. Cek struktur ==\n";
    show("daftar tabel dan view", "SHOW FULL TABLES");

    // 2. Aturan bawaan
    std::cout << "\n== 2. Cek aturan (rules) ==\n";
    const long jml = show("aturan .jpg", "SELECT extension, folder_name FROM rules WHERE extension = '.jpg'");
    expect("jumlah aturan .jpg", jml, 1);

    // 3. Tulis satu sesi + dua pemindahan (path sengaja memuat ' dan \)
    std::cout << "\n== 3. Tulis data (INSERT) ==\n";
    const std::string base = "C:\\Users\\O'Brien\\Downloads";
    run("INSERT sessions",
        "INSERT INTO sessions (session_id, created_at, base_folder, mode, conflict_policy, "
        "is_recursive, moved_count) VALUES ('" + esc(sid) + "', NOW(), '" + esc(base) +
        "', 'Extension', 'Rename', 0, 2)");

    run("INSERT moves #1",
        "INSERT INTO moves (session_id, source_path, destination_path, category, file_size, moved_at) "
        "VALUES ('" + esc(sid) + "', '" + esc(base + "\\foto.jpg") + "', '" +
        esc(base + "\\Images\\foto.jpg") + "', 'Images', 1234, NOW())");

    run("INSERT moves #2",
        "INSERT INTO moves (session_id, source_path, destination_path, category, file_size, moved_at) "
        "VALUES ('" + esc(sid) + "', '" + esc(base + "\\laporan.pdf") + "', '" +
        esc(base + "\\Documents\\laporan.pdf") + "', 'Documents', 5678, NOW())");

    // 4. Baca lewat view riwayat
    std::cout << "\n== 4. Baca data (v_move_history) ==\n";
    const long hist = show("riwayat sesi uji",
        "SELECT file_name, category, status FROM v_move_history WHERE session_id = '" + esc(sid) + "'");
    expect("jumlah baris riwayat", hist, 2);

    // 5. Simulasi undo: view undo harus berisi dua baris sesi uji, lalu ditandai
    std::cout << "\n== 5. Simulasi undo ==\n";
    const long undo1 = show("daftar undo sesi uji",
        "SELECT move_id, source_path FROM v_last_session_undo WHERE session_id = '" + esc(sid) + "'");
    expect("jumlah entri yang bisa di-undo", undo1, 2);

    run("tandai sudah di-undo",
        "UPDATE moves SET undone_at = NOW() WHERE session_id = '" + esc(sid) + "'");

    const long undo2 = show("daftar undo setelah ditandai",
        "SELECT move_id FROM v_last_session_undo WHERE session_id = '" + esc(sid) + "'");
    expect("entri yang masih bisa di-undo", undo2, 0);

    // 6. Bersihkan data uji (moves ikut terhapus lewat ON DELETE CASCADE)
    std::cout << "\n== 6. Bersihkan data uji ==\n";
    run("DELETE sessions uji", "DELETE FROM sessions WHERE session_id = '" + esc(sid) + "'");
    const long sisa = show("sisa moves uji",
        "SELECT move_id FROM moves WHERE session_id = '" + esc(sid) + "'");
    expect("sisa baris moves uji", sisa, 0);

    mysql_close(conn);

    std::cout << "\n" << (failures == 0 ? "SEMUA TES LULUS" : "ADA TES YANG GAGAL")
              << " (gagal: " << failures << ")\n";
    return failures == 0 ? 0 : 1;
}