#include "ConfigParser.hpp"
#include "../FolderGuard/FolderGuard.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <system_error>

using namespace std;

namespace fs = filesystem;

namespace {
    string trim(const string& s) {
        const char* ws = " \t\r\n";
        const auto b = s.find_first_not_of(ws);
        if (b == string::npos) return "";
        const auto e = s.find_last_not_of(ws);
        return s.substr(b, e - b + 1);
    }

    bool hasInvalidChar(const string& s) {
        const string bad = "/\\:*?\"<>|";
        return any_of(s.begin(), s.end(), [&](unsigned char c) {
            return c < 32 || bad.find(static_cast<char>(c)) != string::npos;
        });
    }

    string extensionError(const string& normalized) {
        if (normalized.size() <= 1) return "extensi kosong";
        for (size_t i = 1; i < normalized.size(); ++i) {
            const unsigned char c = static_cast<unsigned char>(normalized[i]);
            if (isspace(c) || c == '.')  {
                return "extensi tidak boleh mengandung spasi atau titik di tengah: " + normalized;
            }
        }
        if (hasInvalidChar(normalized)) return "extensi mengandung karakter tidak valid: " + normalized;
        return "";
    }
}

ConfigParser::ConfigParser(fs::path file) : file_(move(file)) {}

string ConfigParser::normalizeExtension(const string& extension) {
    string e = trim(extension);
    while (!e.empty() && e.front() == '.') e.erase(0, 1);
    if (e.empty()) return "";
        transform(e.begin(), e.end(), e.begin(), [](unsigned char c) { return static_cast<char>(tolower(c));
    });

    return "." + e;
}

bool ConfigParser::isValidFolderName(const string& name) {
    if (name.empty() || name == "." || name == "..") return false;
    if (hasInvalidChar(name)) return false;

    return name.back() != '.' && name.back() != ' ';
}

ConfigResult ConfigParser::load(Classifier& classifier) const {
    ConfigResult result;
    ifstream in(file_);
    if (!in) return result;
    result.fileFound = true;

    string line;
    int lineNo = 0;
    while (getline(in, line)) {
        ++lineNo;

        if (lineNo == 1 && line.compare(0, 3, "\xEF\xBB\xBF") == 0) line.erase(0, 3);

        line = trim(line);
        if (line.empty() || line[0] == '#') continue;

        const string where = "baris " + to_string(lineNo) + ": ";
        const auto eq = line.find('=');
        if (eq == string::npos) {
            result.errors.push_back(where + "tidak ada tanda '=");
            continue;
        }

        const string ext = normalizeExtension(line.substr(0, eq));
        const string folder = trim(line.substr(eq + 1));

        string err = extensionError(ext);
        if (err.empty() && !isValidFolderName(folder) && !FolderGuard::isSpecialTarget(folder)) err = "nama folder atau token tujuan tidak valid: '" + folder + "'";
        if (err.empty() && FolderGuard::isSpecialTarget(folder)) { std::string why; if (FolderGuard::resolveToken(folder, &why).empty()) err = why; }
        if (!err.empty()) {
            result.errors.push_back(where + err);
            continue;
        }

        classifier.setRule(ext, folder);
        ++result.loaded;
    }

    return result;
}

string ConfigParser::addRule(const string& extension, const string& folderIn) const {
    const string ext = normalizeExtension(extension);
    const string folder = trim(folderIn);

    const string err = extensionError(ext);
    if (!err.empty()) return err;
    if (!isValidFolderName(folder) && !FolderGuard::isSpecialTarget(folder)) return "nama folder atau token tujuan tidak valid: '" + folder + "'";
    if (FolderGuard::isSpecialTarget(folder)) { std::string why; if (FolderGuard::resolveToken(folder, &why).empty()) return why; }

    error_code ec;
    if (file_.has_parent_path()) fs::create_directories(file_.parent_path(), ec);

    bool needNewLine = false;
    {
        ifstream in(file_, ios::binary);
        if (in) {
            in.seekg(0, ios::end);
            if (in.tellg() > 0) {
                in.seekg(-1, ios::end);
                char last = '\n';
                in.get(last);
                needNewLine = (last != '\n');
            }
        }
    }
    

    ofstream out(file_, ios::app);
    if (!out) return "gagal menulis ke " + file_.string();
    if (needNewLine) out << '\n';
    out << ext.substr(1) << " = " << folder << '\n';
    return out ? "" : "gagal menulis ke " + file_.string();
}

string ConfigParser::removeRule(const string& extension) const {
    const string ext = normalizeExtension(extension);
    const string err = extensionError(ext);
    if (!err.empty()) return err;

    ifstream in(file_);
    if (!in) return "file aturan tidak ditemukan: " + file_.string();

    vector<string> kept;
    string line;
    bool removed = false;
    bool first = true;
    while (getline(in, line)) {
        if (first && line.compare(0, 3, "\xEF\xBB\xBF") == 0) line.erase(0, 3);
        first = false;

        const string t = trim(line);
        if (!t.empty() && t[0] != '#') {
            const auto eq = t.find('=');
            if (eq != string::npos && normalizeExtension(t.substr(0, eq)) == ext) {
                removed = true;      // baris ini dibuang
                continue;
            }
        }
        kept.push_back(line);        // komentar & baris lain dipertahankan
    }
    in.close();

    if (!removed) return "aturan untuk " + ext + " tidak ada di file config";

    // Tulis ke file sementara dulu, supaya config asli tidak rusak bila gagal.
    fs::path tmp = file_;
    tmp += ".tmp";
    {
        ofstream out(tmp, ios::trunc);
        if (!out) return "gagal menulis ke " + tmp.string();
        for (const auto& l : kept) out << l << '\n';
        if (!out) return "gagal menulis ke " + tmp.string();
    }

    error_code ec;
    fs::rename(tmp, file_, ec);
    if (ec) {
        fs::remove(tmp, ec);
        return "gagal menyimpan perubahan ke " + file_.string();
    }
    return "";
}