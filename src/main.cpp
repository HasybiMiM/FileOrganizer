#include <cctype>
#include <filesystem>
#include <iostream>
#include <limits>
#include <map>
#include <string>
#include <system_error>
#include <vector>
#include <algorithm>
#include <cstdlib>
#include <memory>

#ifdef USE_MYSQL
#include "../src/Database/Database.hpp"
#endif

#include "../src/Classifier/Classifier.hpp"
#include "../src/ConfigParser/ConfigParser.hpp"
#include "../src/Logger/Logger.hpp"
#include "../src/Organizer/Organizer.hpp"
#include "../src/Scanner/Scanner.hpp"
#include "../src/Undo/Undo.hpp"
#include "../src/FolderGuard/FolderGuard.hpp"

using namespace std;
namespace fs = filesystem;

namespace {

void showMenu() {
    cout << "\n=== FILE ORGANIZER ===\n"
         << "1. Organisasi folder\n"
         << "2. Preview (dry run)\n"
         << "3. Undo organisasi terakhir\n"
         << "4. Pengaturan aturan\n"
         << "5. Lihat log\n"
         << "0. Keluar\n"
         << "Pilih menu: ";
}

string prettySession(const string& id) {
    if (id.size() < 15) return id;
    return id.substr(0, 4) + "-" + id.substr(4, 2) + "-" + id.substr(6, 2) + " " +
           id.substr(9, 2) + ":" + id.substr(11, 2) + ":" + id.substr(13, 2);
}

string envPath(const char* name) {
    const char* v = getenv(name);
    return v ? string(v) : string();
}

string normalizePath(const fs::path& p) {
    string s = p.lexically_normal().generic_string();
    while (s.size() > 1 && s.back() == '/') s.pop_back();
    transform(s.begin(), s.end(), s.begin(),
              [](unsigned char c) { return static_cast<char>(tolower(c)); });
    return s;
}

string modeName(OrganizeMode m) {
    switch (m) {
        case OrganizeMode::Date: return "Date";
        case OrganizeMode::Size: return "Size";
        default:                 return "Extension";
    }
}

bool sameOrInside(const string& path, const string& base) {
    if (base.empty()) return false;
    if (path == base) return true;
    return path.size() > base.size() &&
           path.compare(0, base.size(), base) == 0 &&
           path[base.size()] == '/';
}

bool isProtectedFolder(const fs::path& folder) {
    error_code ec;
    fs::path canon = fs::weakly_canonical(folder, ec);
    if (ec) canon = folder;

    if (canon == canon.root_path()) return true;
    const string p = normalizePath(canon);

    const vector<string> systemDirs = {
        envPath("SystemRoot"), envPath("ProgramFiles"),
        envPath("ProgramFiles(x86)"), envPath("ProgramData"),
        "/bin", "/boot", "/dev", "/etc", "/lib", "/lib64", "/proc",
        "/run", "/sbin", "/sys", "/usr", "/var", "/System", "/Library"
    };
    for (const auto& d : systemDirs) {
        if (!d.empty() && sameOrInside(p, normalizePath(d))) return true;
    }

    const vector<string> exactOnly = {
        envPath("USERPROFILE"), envPath("HOME"), "/home", "/Users"
    };
    for (const auto& d : exactOnly) {
        if (!d.empty() && p == normalizePath(d)) return true;
    }
    return false;
}

// Meminta path folder. Mengembalikan path absolut, atau path kosong bila tidak valid.
fs::path askFolder() {
    cout << "Path folder: ";
    string input;
    getline(cin, input);

    while (!input.empty() && isspace(static_cast<unsigned char>(input.back()))) input.pop_back();
    while (!input.empty() && isspace(static_cast<unsigned char>(input.front()))) input.erase(0, 1);
    if (input.size() >= 2 && input.front() == '"' && input.back() == '"') {
        input = input.substr(1, input.size() - 2);
    }

    if (!Scanner::isValidFolder(input)) {
        cout << "Path tidak valid.\n";
        return {};
    }
    const fs::path abs = fs::absolute(input);
    if (isProtectedFolder(abs)) {
        cout << "Folder ini dilindungi, tidak boleh diorganisasi.\n";
        return {};
    }
    return abs;
}

// Meminta mode organisasi. Mengembalikan false bila pilihan tidak dikenal.
bool askMode(OrganizeMode& mode) {
    cout << "Mode organisasi:\n"
         << "  1. Ekstensi (Images, Documents, atau tujuan khusus @Pictures, dll.)\n"
         << "  2. Tanggal modifikasi (2026-11, ...)\n"
         << "  3. Ukuran (Kecil, Sedang, Besar)\n"
         << "Pilih mode: ";
    string input;
    getline(cin, input);
    const char c = input.empty() ? ' ' : input[0];
    if (c == '1') mode = OrganizeMode::Extension;
    else if (c == '2') mode = OrganizeMode::Date;
    else if (c == '3') mode = OrganizeMode::Size;
    else {
        cout << "Mode tidak dikenal.\n";
        return false;
    }
    return true;
}

bool confirm(const string& question) {
    cout << question << " (y/n): ";
    string answer;
    getline(cin, answer);
    return !answer.empty() && (answer[0] == 'y' || answer[0] == 'Y');
}

bool askRecursive() {
    return confirm("Pindai subfolder juga?");
}

void printPlan(const vector<PlannedMove>& plan, const fs::path& base) {
    cout << "\nRencana pemindahan (" << plan.size() << " file):\n";
    bool hasExternal = false;
    for (const auto& p : plan) {
        const fs::path targetDir = p.destinationDirectory.empty() ? base / fs::u8path(p.category) : p.destinationDirectory;
        const fs::path target = targetDir / fs::u8path(p.file.name);
        error_code ec;
        const bool conflict = !p.destinationDirectory.empty() && fs::exists(target, ec);
        cout << "  " << p.file.name << "\n"
             << "    -> " << (p.destinationError.empty() ? target.string() : "[DITOLAK] " + p.destinationError);
        if (conflict) cout << " (nama bentrok, akan diberi nomor)";
        if (p.externalDestination) {
            hasExternal = true;
            cout << "\n       [TUJUAN DI LUAR FOLDER YANG DIRAPIKAN]";
        }
        cout << "\n";
    }
    if (hasExternal) {
        cout << "\nPERINGATAN: Sebagian file akan dipindahkan KELUAR dari folder yang dipilih.\n"
             << "Periksa seluruh path tujuan di atas sebelum melanjutkan.\n";
    }
}

void printSummary(const OrganizeSummary& s) {
    cout << "\nSelesai.\n"
         << "Dipindah : " << s.moved << "\n"
         << "Dilewati : " << s.skipped << "\n"
         << "Gagal    : " << s.failed << "\n";
    for (const auto& e : s.errors) cout << "  ! " << e << "\n";
}

void showLog(const Logger& logger) {
    const auto entries = logger.readAll();
    if (entries.empty()) {
        cout << "Log kosong.\n";
        return;
    }

    string current;
    int sessions = 0;
    for (const auto& e : entries) {
        if (e.sessionId != current) {
            current = e.sessionId;
            ++sessions;
            cout << "\nSesi " << prettySession(current) << "\n";
        }
        const auto& d = e.record.destination;
        cout << "  " << e.record.source.filename().string() << "  ->  "
             << (d.parent_path().filename() / d.filename()).string() << "\n";
    }
    cout << "\nTotal: " << entries.size() << " pemindahan dalam "
         << sessions << " sesi\n";
}


void printConfigResult(const ConfigResult& r) {
    if (!r.fileFound) {
        cout << "File aturan tidak ditemukan, memakai aturan bawaan.\n";
        return;
    }
    cout << r.loaded << " aturan dimuat.\n";
    for (const auto& e : r.errors) cout << "  ! " << e << "\n";
}

void showRules(const Classifier& classifier) {
    map<string, vector<string>> byFolder;
    for (const auto& [ext, folder] : classifier.rules()) byFolder[folder].push_back(ext);

    cout << "\nAturan ekstensi aktif (ekstensi lain masuk ke Others):\n";
    for (const auto& [folder, exts] : byFolder) {
        cout << "  " << folder << ":";
        for (const auto& e : exts) cout << " " << e;
        cout << "\n";
    }
}

void settingsMenu(Classifier& classifier, const ConfigParser& config) {
    while (true) {
        cout << "\n--- Pengaturan aturan ---\n"
             << "1. Lihat aturan aktif\n"
             << "2. Muat ulang dari file config\n"
             << "3. Tambah aturan\n"
             << "4. Hapus aturan\n"
             << "0. Kembali\n"
             << "Pilih: ";
        string input;
        if (!getline(cin, input)) return;
        const char c = input.empty() ? ' ' : input[0];

        if (c == '0') return;
        if (c == '1') {
            showRules(classifier);
        } else if (c == '2') {
            classifier = Classifier();   // reset ke aturan bawaan, lalu terapkan isi file
            printConfigResult(config.load(classifier));
        } else if (c == '3') {
            string ext, folder;
            cout << "Ekstensi (contoh: heic): ";
            getline(cin, ext);
            cout << "Folder tujuan (contoh: Images atau @Pictures/Hasil Uji): ";
            getline(cin, folder);

            const string error = config.addRule(ext, folder);
            if (!error.empty()) {
                cout << "Ditolak: " << error << "\n";
            } else {
                classifier.setRule(ConfigParser::normalizeExtension(ext), folder);
                cout << "Aturan ditambahkan dan disimpan\n";
            }
        } else if (c == '4') {
            string ext;
            cout << "Ekstensi yang dihapus (contoh: heic): ";
            getline(cin, ext);

            if (ext.empty()) {
                cout << "Dibatalkan.\n";
            } else if (!confirm("Hapus aturan untuk " + ConfigParser::normalizeExtension(ext) + "?")) {
                cout << "Dibatalkan.\n";
            } else {
                const string error = config.removeRule(ext);
                if (!error.empty()) {
                    cout << "Ditolak: " << error << "\n";
                } else {
                    classifier = Classifier();          // reset ke aturan bawaan
                    printConfigResult(config.load(classifier));
                    cout << "Aturan dihapus dan disimpan.\n";
                }
            }
        } else {
            cout << "Pilihan tidak dikenal.\n";
        }
    }
}

} // namespace

int main() {
    Classifier classifier;
    Logger logger;         
    ConfigParser config; 

#ifdef USE_MYSQL
    {
        DbConfig dbCfg;
        if (Database::loadConfig("config/db.txt", dbCfg)) {
            auto db = make_shared<Database>(dbCfg);
            if (db->connect()) {
                logger.useDatabase(db);
                cout << "Log memakai MySQL (" << dbCfg.database << ").\n";
            } else {
                cout << "MySQL tidak bisa dipakai (" << db->lastError()
                     << "), log memakai file teks.\n";
            }
        }
    }
#endif

    printConfigResult(config.load(classifier));

    int choice = -1;
    while (choice != 0) {
        showMenu();
        if (!(cin >> choice)) {
            if (cin.eof()) break;
            cin.clear();
            cin.ignore(numeric_limits<streamsize>::max(), '\n');
            cout << "Input tidak valid.\n";
            choice = -1;
            continue;
        }
        // Buang sisa baris supaya getline di bawah tidak membaca Enter sisa.
        cin.ignore(numeric_limits<streamsize>::max(), '\n');

        switch (choice) {
            case 1: {
                const fs::path base = askFolder();
                if (base.empty()) break;
                OrganizeMode mode;
                if (!askMode(mode)) break;
                const bool recursive = askRecursive();
                const auto plan = buildPlan(base, recursive, classifier, mode);
                if (plan.empty()) { cout << "Tidak ada file untuk diorganisasi.\n"; break; }
                cout << "\nFolder yang dirapikan: " << base.string() << "\n";
                printPlan(plan, base);
                if (!confirm("Lanjutkan pemindahan sesuai path di atas?")) {
                    cout << "Dibatalkan, tidak ada file yang dipindah.\n";
                    break;
                }
                SessionMeta meta;
                meta.mode = modeName(mode);
                meta.recursive = recursive;
                printSummary(executePlan(plan, base, ConflictPolicy::Rename, logger, meta));
                break;
            }
            case 2: {
                const fs::path base = askFolder();
                if (base.empty()) break;
                OrganizeMode mode;
                if (!askMode(mode)) break;
                const bool recursive = askRecursive();
                const auto plan = buildPlan(base, recursive, classifier, mode);
                if (plan.empty()) { cout << "Tidak ada file untuk diorganisasi.\n"; break; }
                printPlan(plan, base);
                if (confirm("\nLanjutkan organisasi?")) {
                    SessionMeta meta;
                    meta.mode = modeName(mode);
                    meta.recursive = recursive;
                    printSummary(executePlan(plan, base, ConflictPolicy::Rename, logger, meta));
                } else {
                    cout << "Dibatalkan, tidak ada file yang dipindah.\n";
                }
                break;
            }
            case 3: {
                const UndoSummary u = undoLastSession(logger);
                if (!u.hadSession) { cout << "Tidak ada yang bisa di-undo.\n"; break; }
                cout << "Dikembalikan: " << u.restored << ", gagal: " << u.failed << "\n";
                for (const auto& m : u.errors) cout << "  ! " << m << "\n";
                break;
            }
            case 4: settingsMenu(classifier, config); break;
            case 5: showLog(logger); break;
            case 0: cout << "Sampai jumpa.\n"; break;
            default: cout << "Menu tidak dikenal.\n";
        }
    }
    return 0;
}