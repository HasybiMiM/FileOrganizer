#include <iostream>
#include <limits>
#include <string>

// Connector
#include "Scanner.hpp"
#include "Classifier.hpp"
#include "Mover.hpp"
#include "Logger.hpp"
#include "Undo.hpp"

using namespace std;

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
    return 
    id.substr(0, 4) + "-" + id.substr(4, 2) + "-" + id.substr(6, 2) + " " + 
    id.substr(9, 2) + ";" + id.substr(11, 2) + ":" + id.substr(13, 2);
}

int main() {
    Classifier classifier;
    Logger logger;

    int choice = 1;
    while (choice !=0 ) {
        showMenu();
        if (!(cin >> choice)) {
            cin.clear();
            cin.ignore(numeric_limits<streamsize>::max(), '\n');
            cout << "Input tidak valid.\n";
            choice = -1;
            continue;
        }
        switch (choice) {
            case 1: {
                cin.ignore(numeric_limits<streamsize>::max(), '\n');
                cout << "Path folder : ";
                string path;
                getline(cin, path);
                if (!Scanner::isValidFolder(path)) {
                    cout << "Path tidak valid.\n"; break;
                }
                int moved = 0, skipped = 0, failed = 0;
                string sessionId = Logger::newSessionId();
                for (const auto& f :Scanner::scan(path)) {
                    auto r = Mover::moveToCategory(f, path, classifier.classifyByExtension(f), ConflictPolicy::Rename);
                    if (r.status == MoveStatus::Moved) { ++moved; logger.append(sessionId, r.record); }
                    else if (r.status == MoveStatus::Skipped) skipped++;
                    else {++failed; cout << f.name << ": " << r.message << "\n";};
                }
                cout << "Dipindah: " << moved << ", Dilewati: " << skipped << ", Gagal: " << failed << "\n";
                }
                break;
            case 2: cout << "[TODO] Preview\n"; break;
            case 3: {
                UndoSummary u = undoLastSession(logger);
                if (!u.hadSession) { cout << "Tidak ada yang bsa di undo.\n"; break; }
                cout << "Dikembalikan: " << u.restored << ", gagal: " << u.failed << "\n"; 
                for (const auto& m : u.errors) cout << "  " << m << "\n";
                break; 
            }
            case 4: cout << "[TODO] Pengaturan aturan\n"; break;
            case 5: {
               auto entries = logger.readAll();
               if (entries.empty()) { cout << "Log kosong.\n"; break; }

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
               cout << "\nTotal: " << entries.size() << " pemindahan dalam " << sessions << " sesi\n"; 

               break;
            }
            case 0: cout << "Keluar dari program.\n"; break;
            default: cout << "Pilihan tidak valid.\n"; break;
        }
    }

    return 0;
}