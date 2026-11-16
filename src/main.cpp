#include <iostream>
#include <limits>
#include <string>
#include "Scanner.hpp"
#include "Classifier.hpp"
#include "Mover.hpp"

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

int main() {
    Classifier classifier;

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
                for (const auto& f :Scanner::scan(path)) {
                    auto r = Mover::moveToCategory(f, path, classifier.classifyByExtension(f), ConflictPolicy::Rename);
                    if (r.status == MoveStatus::Moved) moved++;
                    else if (r.status == MoveStatus::Skipped) skipped++;
                    else {++failed; cout << f.name << ": " << r.message << "\n";};
                }
                cout << "Dipindah: " << moved << ", Dilewati: " << skipped << ", Gagal: " << failed << "\n";
                }
                break;
            case 2: cout << "[TODO] Preview\n"; break;
            case 3: cout << "[TODO] Undo\n"; break;
            case 4: cout << "[TODO] Pengaturan aturan\n"; break;
            case 5: cout << "[TODO] Lihat log\n"; break;
            case 0: cout << "Keluar dari program.\n"; break;
            default: cout << "Pilihan tidak valid.\n"; break;
        }
    }

    return 0;
}