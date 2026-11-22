#include <cctype>
#include <filesystem>
#include <iostream>
#include <limits>
#include <string>
#include <system_error>
#include <vector>

#include "Classifier.hpp"
#include "Logger.hpp"
#include "Organizer.hpp"
#include "Scanner.hpp"
#include "Undo.hpp"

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
    return fs::absolute(input);
}

// Meminta mode organisasi. Mengembalikan false bila pilihan tidak dikenal.
bool askMode(OrganizeMode& mode) {
    cout << "Mode organisasi:\n"
              << "  1. Ekstensi (Images, Documents, ...)\n"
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

void printPlan(const vector<PlannedMove>& plan, const fs::path& base) {
    cout << "\nRencana pemindahan (" << plan.size() << " file):\n";
    for (const auto& p : plan) {
        error_code ec;
        const bool conflict = fs::exists(base / p.category / p.file.name, ec);
        cout << "  " << p.file.name << "  ->  " << p.category << "/";
        if (conflict) cout << "   (nama bentrok, akan diberi nomor)";
        cout << "\n";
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

} // namespace

int main() {
    Classifier classifier;
    Logger logger;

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
        cin.ignore(numeric_limits<streamsize>::max(), '\n');

        switch (choice) {
            case 1: {
                const fs::path base = askFolder();
                if (base.empty()) break;
                OrganizeMode mode;
                if (!askMode(mode)) break;
                const auto plan = buildPlan(base, false, classifier, mode);
                if (plan.empty()) { cout << "Tidak ada file untuk diorganisasi.\n"; break; }
                printSummary(executePlan(plan, base, ConflictPolicy::Rename, logger));
                break;
            }
            case 2: {
                const fs::path base = askFolder();
                if (base.empty()) break;
                OrganizeMode mode;
                if (!askMode(mode)) break;
                const auto plan = buildPlan(base, false, classifier, mode);
                if (plan.empty()) { cout << "Tidak ada file untuk diorganisasi.\n"; break; }
                printPlan(plan, base);
                if (confirm("\nLanjutkan organisasi?")) {
                    printSummary(executePlan(plan, base, ConflictPolicy::Rename, logger));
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
            case 4: cout << "[TODO] Pengaturan aturan (ConfigParser)\n"; break;
            case 5: showLog(logger); break;
            case 0: cout << "Sampai jumpa.\n"; break;
            default: cout << "Menu tidak dikenal.\n";
        }
    }
    return 0;
}