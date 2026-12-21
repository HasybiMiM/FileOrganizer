#include <cassert>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include "../src/FolderGuard/FolderGuard.hpp"
#include "../src/Mover/Mover.hpp"
#include "../src/Undo/Undo.hpp"
#include "../src/Logger/Logger.hpp"
#include "../src/ConfigParser/ConfigParser.hpp"
#include "../src/Classifier/Classifier.hpp"

namespace fs = std::filesystem;

int main() {
    const fs::path temp = fs::temp_directory_path() / "fileorganizer_uji_inti";
    std::error_code ec;
    fs::remove_all(temp, ec);
    fs::create_directories(temp / "source");
    fs::create_directories(temp / "external" / "Hasil Uji");

    // 1. Token dikenal dan subfolder dengan spasi diterima.
    assert(FolderGuard::isSpecialTarget("@Pictures"));
    assert(FolderGuard::isSpecialTarget("@Pictures/Hasil Uji"));
    assert(FolderGuard::resolveToken("@BukanFolder").empty());
    assert(FolderGuard::resolveToken("@Pictures/../Documents").empty());
    const fs::path pictures = FolderGuard::resolveToken("@Pictures");
    if (!pictures.empty()) assert(pictures.is_absolute());

    // 2. Root dan folder sistem ditolak.
    assert(!FolderGuard::isSafeDestination(fs::path("/")));
#ifndef _WIN32
    assert(!FolderGuard::isSafeDestination(fs::path("/etc")));
#endif

    // 3. ConfigParser menerima token khusus beserta subfolder yang memiliki spasi.
    const fs::path rulesFile = temp / "rules.txt";
    { std::ofstream rules(rulesFile); rules << "jpg = @Pictures\n" << "png = @Pictures/Hasil Uji\n" << "bad = @Unknown\n"; }
    Classifier classifier;
    ConfigParser parser(rulesFile);
    ConfigResult loaded = parser.load(classifier);
    assert(loaded.fileFound);
    assert(loaded.loaded == 2);
    assert(loaded.errors.size() == 1);
    assert(classifier.rules().at(".jpg") == "@Pictures");
    assert(classifier.rules().at(".png") == "@Pictures/Hasil Uji");

    // 4. Pemindahan ke tujuan eksternal dan undo tidak menghapus folder eksternal.
    const fs::path source = temp / "source" / "contoh.txt";
    { std::ofstream out(source); out << "isi pengujian"; }
    FileInfo info;
    info.path = source;
    info.name = source.filename().string();
    info.extension = ".txt";
    const fs::path external = temp / "external" / "Hasil Uji";
    Logger logger(temp / "history.log");
    const std::string session = Logger::newSessionId();
    MoveResult moved = Mover::moveToDirectory(info, external, ConflictPolicy::Rename);
    assert(moved.status == MoveStatus::Moved);
    assert(fs::exists(moved.record.destination));
    assert(logger.append(session, moved.record));

    UndoSummary undone = undoLastSession(logger);
    assert(undone.hadSession);
    assert(undone.restored == 1);
    assert(fs::exists(source));
    assert(fs::exists(external)); // folder eksternal tetap ada

    // 5. Folder tujuan yang dibuat oleh Mover juga tidak dihapus oleh undo.
    const fs::path createdByProgram = temp / "external-created" / "Subfolder";
    const fs::path secondSource = temp / "source" / "kedua.txt";
    { std::ofstream out(secondSource); out << "data kedua"; }
    FileInfo second;
    second.path = secondSource;
    second.name = secondSource.filename().string();
    second.extension = ".txt";
    MoveResult secondMove = Mover::moveToDirectory(second, createdByProgram, ConflictPolicy::Rename);
    assert(secondMove.status == MoveStatus::Moved);
    assert(logger.append(session + "-second", secondMove.record));
    // Undo memproses sesi terakhir, lalu sesi pertama.
    UndoSummary secondUndo = undoLastSession(logger);
    assert(secondUndo.restored == 1);
    assert(fs::exists(secondSource));
    assert(fs::is_directory(createdByProgram));
    assert(fs::is_directory(external));
    fs::remove_all(temp, ec);
    std::cout << "Semua uji Folder tujuan khusus lulus.\\n";
    return 0;
}
