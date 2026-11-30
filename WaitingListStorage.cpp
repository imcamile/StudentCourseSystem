#include "WaitingListStorage.h"
#include <cerrno>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <limits>
#include <set>
#include <sstream>
#include <sys/stat.h>
#include <utility>

namespace {
int fileStatus(const std::string& filename) {
#ifdef _WIN32
    struct _stat info;
    if (_stat(filename.c_str(), &info) == 0) return (info.st_mode & _S_IFREG) ? 1 : -1;
#else
    struct stat info;
    if (stat(filename.c_str(), &info) == 0) return S_ISREG(info.st_mode) ? 1 : -1;
#endif
    return errno == ENOENT ? 0 : -1;
}
std::string trim(const std::string& text) {
    const std::size_t first = text.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return "";
    return text.substr(first, text.find_last_not_of(" \t\r\n") - first + 1);
}
bool sequenceNumber(const std::string& text, unsigned long long& number) {
    if (text.empty()) return false;
    unsigned long long value = 0;
    const unsigned long long maximum = std::numeric_limits<unsigned long long>::max();
    for (char c : text) {
        if (c < '0' || c > '9') return false;
        const unsigned digit = static_cast<unsigned>(c - '0');
        if (value > (maximum - digit) / 10) return false;
        value = value * 10 + digit;
    }
    if (value == 0) return false;
    number = value;
    return true;
}
bool validIds(const WaitingEntry& entry) {
    if (entry.studentId.size() < 6 || entry.studentId.size() > 10 || entry.courseId.size() != 5)
        return false;
    for (char c : entry.studentId) if (c < '0' || c > '9') return false;
    for (std::size_t i = 0; i < 5; ++i) {
        const char c = entry.courseId[i];
        if (i < 2 ? (c < 'A' || c > 'Z') : (c < '0' || c > '9')) return false;
    }
    return true;
}
}

bool WaitingListStorage::read(const std::string& filename, std::vector<WaitingEntry>& entries,
                              std::string& error) {
    error.clear();
    const int state = fileStatus(filename);
    if (state == 0) {
        std::cout << "候补文件不存在：" << filename << "，按空队列加载。\n";
        entries.clear();
        return true;
    }
    if (state < 0) { error = "路径不可访问或不是普通文件：" + filename; return false; }
    std::ifstream in(filename.c_str(), std::ios::binary);
    if (!in) { error = "无法打开候补文件：" + filename; return false; }
    std::vector<WaitingEntry> loaded;
    std::string text;
    std::size_t line = 0;
    while (std::getline(in, text)) {
        ++line;
        if (line == 1 && text.compare(0, 3, "\xEF\xBB\xBF") == 0) text.erase(0, 3);
        std::vector<std::string> fields;
        std::size_t start = 0;
        for (;;) {
            const std::size_t comma = text.find(',', start);
            fields.push_back(trim(text.substr(start, comma - start)));
            if (comma == std::string::npos) break;
            start = comma + 1;
        }
        WaitingEntry entry;
        if (fields.size() != 3 || !sequenceNumber(fields[0], entry.sequence)) {
            std::cout << "跳过 " << filename << " 第" << line << "行：字段数量或申请序号非法。\n";
            continue;
        }
        entry.courseId = fields[1]; entry.studentId = fields[2];
        if (!validIds(entry)) {
            std::cout << "跳过 " << filename << " 第" << line << "行：课程号或学号格式非法。\n";
            continue;
        }
        loaded.push_back(entry);
    }
    if (in.bad() || (!in.eof() && in.fail())) { error = "候补文件读取中断：" + filename; return false; }
    entries.swap(loaded);
    return true;
}

bool WaitingListStorage::write(const std::string& filename,
                               const std::vector<WaitingEntry>& entries, std::string& error) {
    error.clear();
    const std::string temporary = filename + ".tmp", backup = filename + ".bak";
    if (fileStatus(filename) < 0 || fileStatus(temporary) != 0 || fileStatus(backup) != 0) {
        error = "候补路径不可用或已有临时/备份文件：" + filename;
        return false;
    }
    std::set<unsigned long long> sequences;
    std::set<std::pair<std::string, std::string>> selected;
    std::ostringstream text;
    for (const WaitingEntry& entry : entries) {
        if (entry.sequence == 0 || !validIds(entry) || !sequences.insert(entry.sequence).second ||
            !selected.insert(std::make_pair(entry.courseId, entry.studentId)).second) {
            error = "候补数据含非法字段、重复序号或重复申请。";
            return false;
        }
        text << entry.sequence << ',' << entry.courseId << ',' << entry.studentId << '\n';
    }
    std::ofstream out(temporary.c_str(), std::ios::binary | std::ios::trunc);
    if (out) { out << text.str(); out.close(); }
    if (!out) {
        std::remove(temporary.c_str());
        error = "无法完整写入候补临时文件：" + temporary;
        return false;
    }
    const bool hadOriginal = fileStatus(filename) == 1;
    if (hadOriginal && std::rename(filename.c_str(), backup.c_str()) != 0) {
        std::remove(temporary.c_str());
        error = "无法备份原候补文件：" + filename;
        return false;
    }
    if (std::rename(temporary.c_str(), filename.c_str()) != 0) {
        error = "无法替换候补文件：" + filename;
        if (hadOriginal && std::rename(backup.c_str(), filename.c_str()) != 0)
            error += "；恢复失败，请保留并手动恢复 " + backup;
        std::remove(temporary.c_str());
        return false;
    }
    if (hadOriginal && std::remove(backup.c_str()) != 0)
        std::cout << "提示：候补已保存，但旧备份未清理：" << backup << '\n';
    return true;
}
