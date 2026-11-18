#include "logger.hpp"

#include <chrono>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <system_error>
#include <utility>

using namespace std;

namespace fs = std::filesystem;

Logger::Logger(fs::path logFile) : logFile_(move(logFile)) { }

string Logger::newSessionId() {
    using namespace std::chrono;
    const auto now = system_clock::now();
    const time_t t = system_clock::to_time_t(now);
    const auto ms = duration_cast<milliseconds>(now.time_since_epoch()).count() % 1000;

    tm tm{};
    #ifdef _WIN32
        localtime_s(&tm, &t);
    #else
        localtime_r(&t, &tm);
    #endif

    ostringstream out;
    out << put_time(&tm, "%Y%m%d-%H%M%S") << '-'
        << setw(3) << setfill('0') << ms;
    return out.str();
}

bool Logger::append(const string& sessionId, const MoveRecord& record) const {
    error_code ec;
    if (logFile_.has_parent_path()) {
        fs::create_directories(logFile_.parent_path(), ec);
    }
    ofstream out(logFile_, ios::app);
    if (!out) return false;
    out << sessionId << '\t' << record.source.string() << '\t'
        << record.destination.string() << '\n';
    return static_cast<bool>(out);
}

vector<logEntry> Logger::readAll() const {
    vector<logEntry> entries;
    ifstream in(logFile_);
    string line;
    while (getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();

        const auto t1 = line.find('\t');
        const auto t2 = (t1 == string::npos) ? string::npos : line.find('\t', t1 + 1);

        if (t1 == string::npos || t2 == string::npos) continue;

        logEntry e;
        e.sessionId = line.substr(0, t1);
        e.record.source = line.substr(t1 + 1, t2 - t1 - 1);
        e.record.destination = line.substr(t2 + 1);
        entries.push_back(move(e));
    }
    return entries;
}

vector<logEntry> Logger::lastSession() const {
    vector<logEntry> all = readAll();
    vector<logEntry> result;
    if (all.empty()) return result;

    const string last = all.back().sessionId;
    for (auto& e : all) {
        if (e.sessionId == last) result.push_back(move(e));
    }
    return result;
}

bool Logger::removeSession(const string& sessionId) const {
    const vector<logEntry> all = readAll();
    ofstream out(logFile_, ios::trunc);
    if (!out) return false;
    for (const auto& e : all) {
        if (e.sessionId == sessionId) continue;
        out << e.sessionId << '\t' << e.record.source.string() << '\t'
            << e.record.destination.string() << '\n';
    }
    return static_cast<bool>(out);
}