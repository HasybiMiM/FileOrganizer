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

namespace fs = std::filesystem;

namespace {

void showMenu() {
    std::cout << "\n=== FILE ORGANIZER ===\n"
              << "1. Organisasi folder\n"
              << "2. Preview (dry run)\n"
              << "3. Undo organisasi terakhir\n"
              << "4. Pengaturan aturan\n"
              << "5. Lihat log\n"
              << "0. Keluar\n"
              << "Pilih menu: ";
}

std::string prettySession(const std::string& id) {
    if (id.size() < 15) return id;
    return id.substr(0, 4) + "-" + id.substr(4, 2) + "-" + id.substr(6, 2) + " " +
           id.substr(9, 2) + ":" + id.substr(11, 2) + ":" + id.substr(13, 2);
}

// Meminta path folder. Mengembalikan path absolut, atau path kosong bila tidak valid.
fs::path askFolder() {
    std::cout << "Path folder: ";
    std::string input;
    std::getline(std::cin, input);

    while (!input.empty() && std::isspace(static_cast<unsigned char>(input.back()))) input.pop_back();
    while (!input.empty() && std::isspace(static_cast<unsigned char>(input.front()))) input.erase(0, 1);
    if (input.size() >= 2 && input.front() == '"' && input.back() == '"') {
        input = input.substr(1, input.size() - 2);
    }

    if (!Scanner::isValidFolder(input)) {
        std::cout << "Path tidak valid.\n";
        return {};
    }
    return fs::absolute(input);
}

bool confirm(const std::string& question) {
    std::cout << question << " (y/n): ";
    std::string answer;
    std::getline(std::cin, answer);
    return !answer.empty() && (answer[0] == 'y' || answer[0] == 'Y');
}

void printPlan(const std::vector<PlannedMove>& plan, const fs::path& base) {
    std::cout << "\nRencana pemindahan (" << plan.size() << " file):\n";
    for (const auto& p : plan) {
        std::error_code ec;
        const bool conflict = fs::exists(base / p.category / p.file.name, ec);
        std::cout << "  " << p.file.name << "  ->  " << p.category << "/";
        if (conflict) std::cout << "   (nama bentrok, akan diberi nomor)";
        std::cout << "\n";
    }
}

void printSummary(const OrganizeSummary& s) {
    std::cout << "\nSelesai.\n"
              << "Dipindah : " << s.moved << "\n"
              << "Dilewati : " << s.skipped << "\n"
              << "Gagal    : " << s.failed << "\n";
    for (const auto& e : s.errors) std::cout << "  ! " << e << "\n";
}

void showLog(const Logger& logger) {
    const auto entries = logger.readAll();
    if (entries.empty()) {
        std::cout << "Log kosong.\n";
        return;
    }

    std::string current;
    int sessions = 0;
    for (const auto& e : entries) {
        if (e.sessionId != current) {
            current = e.sessionId;
            ++sessions;
            std::cout << "\nSesi " << prettySession(current) << "\n";
        }
        const auto& d = e.record.destination;
        std::cout << "  " << e.record.source.filename().string() << "  ->  "
                  << (d.parent_path().filename() / d.filename()).string() << "\n";
    }
    std::cout << "\nTotal: " << entries.size() << " pemindahan dalam "
              << sessions << " sesi\n";
}

} // namespace

int main() {
    Classifier classifier;
    Logger logger;

    int choice = -1;
    while (choice != 0) {
        showMenu();
        if (!(std::cin >> choice)) {
            if (std::cin.eof()) break;
            std::cin.clear();
            std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
            std::cout << "Input tidak valid.\n";
            choice = -1;
            continue;
        }
        std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');

        switch (choice) {
            case 1: {
                const fs::path base = askFolder();
                if (base.empty()) break;
                const auto plan = buildPlan(base, false, classifier);
                if (plan.empty()) { std::cout << "Tidak ada file untuk diorganisasi.\n"; break; }
                printSummary(executePlan(plan, base, ConflictPolicy::Rename, logger));
                break;
            }
            case 2: {
                const fs::path base = askFolder();
                if (base.empty()) break;
                const auto plan = buildPlan(base, false, classifier);
                if (plan.empty()) { std::cout << "Tidak ada file untuk diorganisasi.\n"; break; }
                printPlan(plan, base);
                if (confirm("\nLanjutkan organisasi?")) {
                    printSummary(executePlan(plan, base, ConflictPolicy::Rename, logger));
                } else {
                    std::cout << "Dibatalkan, tidak ada file yang dipindah.\n";
                }
                break;
            }
            case 3: {
                const UndoSummary u = undoLastSession(logger);
                if (!u.hadSession) { std::cout << "Tidak ada yang bisa di-undo.\n"; break; }
                std::cout << "Dikembalikan: " << u.restored << ", gagal: " << u.failed << "\n";
                for (const auto& m : u.errors) std::cout << "  ! " << m << "\n";
                break;
            }
            case 4: std::cout << "[TODO] Pengaturan aturan (ConfigParser)\n"; break;
            case 5: showLog(logger); break;
            case 0: std::cout << "Sampai jumpa.\n"; break;
            default: std::cout << "Menu tidak dikenal.\n";
        }
    }
    return 0;
}