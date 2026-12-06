#include "FileManager.h"
#include "Student.h"
#include "Course.h"
#include <iostream>
#include <fstream>
#include <sstream>
#include <set>
#include <map>
#include <cerrno>
#include <cstdio>
#include <sys/stat.h>

namespace {
struct Row { std::vector<std::string> fields; std::size_t line; };
std::string trim(const std::string& text) {
    const auto begin = text.find_first_not_of(" \t\r\n");
    if (begin == std::string::npos) return "";
    return text.substr(begin, text.find_last_not_of(" \t\r\n") - begin + 1);
}
bool integer(const std::string& text, int& value) {
    if (text.empty()) return false;
    for (char c : text) if (c < '0' || c > '9') return false;
    std::istringstream in(text);
    return static_cast<bool>(in >> value);
}
bool safeField(const std::string& value) { return value.find_first_of(",\r\n") == std::string::npos; }
// 0不存在，1普通文件，-1无法访问或不是普通文件。
int status(const std::string& filename) {
#ifdef _WIN32
    struct _stat info;
    const int result = _stat(filename.c_str(), &info);
    if (result == 0) return (info.st_mode & _S_IFREG) ? 1 : -1;
#else
    struct stat info;
    const int result = stat(filename.c_str(), &info);
    if (result == 0) return S_ISREG(info.st_mode) ? 1 : -1;
#endif
    return errno == ENOENT ? 0 : -1;
}
void skipped(const std::string& filename, std::size_t line, const char* reason) {
    std::cout << "跳过 " << filename << " 第" << line << "行：" << reason << "\n";
}
bool readRows(const std::string& filename, std::size_t count, std::vector<Row>& rows) {
    const int state = status(filename);
    if (state == 0) {
        std::cout << "文件不存在：" << filename << "，对应数据按空库加载。\n"; return true;
    }
    if (state < 0) { std::cout << "加载失败：无法访问普通文件 " << filename << "\n"; return false; }
    std::ifstream in(filename.c_str(), std::ios::binary);
    if (!in) { std::cout << "加载失败：无法打开 " << filename << "\n"; return false; }
    std::string text; std::size_t line = 0;
    while (std::getline(in, text)) {
        ++line;
        if (line == 1 && text.compare(0, 3, "\xEF\xBB\xBF") == 0) text.erase(0, 3);
        Row row; row.line = line;
        // 保留末尾空字段，区分 sid,cid, 与缺第三列的 sid,cid。
        std::size_t start = 0;
        for (;;) {
            const auto comma = text.find(',', start);
            row.fields.push_back(trim(text.substr(start, comma - start)));
            if (comma == std::string::npos) break;
            start = comma + 1;
        }
        if (row.fields.size() != count) { skipped(filename, line, "字段数量不正确"); continue; }
        rows.push_back(row);
    }
    if (in.bad() || (!in.eof() && in.fail())) { std::cout << "加载失败：读取中断 " << filename << "\n"; return false; }
    return true;
}
struct SaveFile { std::string name, text; bool backed = false; bool installed = false; };
// 三份临时文件全部写完后才替换；普通I/O失败时回退，避免直接截断旧数据。
bool writeFiles(std::vector<SaveFile>& files) {
    for (const auto& f : files) {
        if (status(f.name) < 0 || status(f.name + ".tmp") != 0 || status(f.name + ".bak") != 0) {
            std::cout << "保存失败：路径不可用或已有临时/备份文件：" << f.name << "\n"; return false;
        }
    }
    bool ok = true;
    for (const auto& f : files) {
        std::ofstream out((f.name + ".tmp").c_str(), std::ios::binary | std::ios::trunc);
        if (out) { out << f.text; out.close(); }
        if (!out) { std::cout << "保存失败：无法完整写入 " << f.name << "\n"; ok = false; break; }
    }
    if (ok) {
        for (auto& f : files) {
            if (status(f.name) == 1) {
                if (std::rename(f.name.c_str(), (f.name + ".bak").c_str()) != 0) { ok = false; break; }
                f.backed = true;
            }
            if (std::rename((f.name + ".tmp").c_str(), f.name.c_str()) != 0) { ok = false; break; }
            f.installed = true;
        }
    }
    if (!ok) {
        std::cout << "保存未完成，正在恢复原文件。\n";
        for (auto& f : files) {
            if (f.installed && std::remove(f.name.c_str()) != 0) std::cout << "恢复失败：无法移除新文件 " << f.name << "\n";
            if (f.backed && std::rename((f.name + ".bak").c_str(), f.name.c_str()) != 0)
                std::cout << "请保留并手动恢复备份：" << f.name << ".bak\n";
            std::remove((f.name + ".tmp").c_str());
        }
        return false;
    }
    for (const auto& f : files) {
        if (f.backed && std::remove((f.name + ".bak").c_str()) != 0)
            std::cout << "提示：旧备份未能清理，请检查 " << f.name << ".bak\n";
    }
    return true;
}
}

FileManager::FileManager(StudentManager& students, CourseManager& courses,
                         std::vector<Enrollment>& records, const std::string& directory)
    : students_(students), courses_(courses), records_(records), directory_(directory) {}
std::string FileManager::path(const std::string& filename) const {
    return directory_.empty() ? filename : directory_ + "/" + filename;
}

bool FileManager::loadAll() {
    if (prepareExtensionLoad_ && !prepareExtensionLoad_()) {
        std::cout << "本次加载取消：扩展数据读取失败，原内存数据保持不变。\n";
        return false;
    }
    std::vector<Row> sr, cr, er;
    const std::string sf = path("students.txt"), cf = path("courses.txt"), ef = path("enrollments.txt");
    if (!readRows(sf, 3, sr) || !readRows(cf, 5, cr) || !readRows(ef, 3, er)) {
        std::cout << "本次加载取消，原内存数据保持不变。\n"; return false;
    }
    std::vector<Student> students; std::vector<Course> courses; std::vector<Enrollment> records;
    std::set<std::string> studentIds, courseIds;
    std::map<std::string, std::size_t> courseLines;
    for (const auto& row : sr) {
        const auto& f = row.fields;
        if (!students_.isValidId(f[0]) || f[1].empty() || !students_.isValidType(f[2]) || !studentIds.insert(f[0]).second) {
            skipped(sf, row.line, "学号、姓名、类型非法或学号重复"); continue;
        }
        students.emplace_back(f[0], f[1], f[2]);
    }
    for (const auto& row : cr) {
        const auto& f = row.fields; int credit = 0, capacity = 0;
        if (!CourseManager::isValidCourseId(f[0]) || f[1].empty() || !integer(f[2], credit) || credit < 1 || credit > 6 ||
            !integer(f[3], capacity) || capacity < 1 || capacity > 200 || f[4] == f[0] ||
            (!f[4].empty() && !CourseManager::isValidCourseId(f[4])) || !courseIds.insert(f[0]).second) {
            skipped(cf, row.line, "课程字段非法或课程号重复"); continue;
        }
        courses.emplace_back(f[0], f[1], credit, capacity, f[4]); courseLines[f[0]] = row.line;
    }
    // 全部课程先读入，再验证先修引用，允许先修课写在后面。
    bool changed;
    do {
        changed = false;
        for (auto it = courses.begin(); it != courses.end();) {
            if (!it->getPrerequisite().empty() && !courseIds.count(it->getPrerequisite())) {
                skipped(cf, courseLines[it->getId()], "先修课不存在或其记录无效");
                courseIds.erase(it->getId()); it = courses.erase(it); changed = true;
            } else ++it;
        }
    } while (changed);
    std::map<std::string, int> capacities, counts;
    for (const auto& c : courses) capacities[c.getId()] = c.getCapacity();
    std::set<std::pair<std::string, std::string>> selected;
    for (const auto& row : er) {
        const auto& f = row.fields; int score = -1;
        const auto key = std::make_pair(f[0], f[1]);
        if (!studentIds.count(f[0]) || !courseIds.count(f[1]) ||
            (!f[2].empty() && (!integer(f[2], score) || score < 0 || score > 100)) ||
            selected.count(key) || counts[f[1]] >= capacities[f[1]]) {
            skipped(ef, row.line, "学生/课程不存在、成绩非法、重复选课或容量已满"); continue;
        }
        selected.insert(key); ++counts[f[1]]; records.emplace_back(f[0], f[1], score);
    }
    students_.students.swap(students); courses_.courses.swap(courses); records_.swap(records);
    std::cout << "加载完成：" << students_.students.size() << "名学生，" << courses_.courses.size()
              << "门课程，" << records_.size() << "条选课记录。\n";
    if (commitExtensionLoad_) commitExtensionLoad_();
    return true;
}

bool FileManager::saveAll() {
    std::ostringstream st, ct, et;
    std::set<std::string> studentIds, courseIds;
    for (const auto& s : students_.students) {
        if (!students_.isValidId(s.getId()) || s.getName().empty() || !safeField(s.getName()) ||
            !students_.isValidType(s.getType()) || !studentIds.insert(s.getId()).second) {
            std::cout << "保存失败：学生数据非法，或姓名包含逗号/换行。\n"; return false;
        }
        st << s.getId() << ',' << s.getName() << ',' << s.getType() << '\n';
    }
    std::map<std::string, int> capacities, counts;
    for (const auto& c : courses_.courses) {
        if (!CourseManager::isValidCourseId(c.getId()) || c.getName().empty() || !safeField(c.getName()) ||
            c.getCredit() < 1 || c.getCredit() > 6 || c.getCapacity() < 1 || c.getCapacity() > 200 ||
            c.getPrerequisite() == c.getId() || !courseIds.insert(c.getId()).second) {
            std::cout << "保存失败：课程数据非法，或名称包含逗号/换行。\n"; return false;
        }
        capacities[c.getId()] = c.getCapacity();
        ct << c.getId() << ',' << c.getName() << ',' << c.getCredit() << ',' << c.getCapacity() << ',' << c.getPrerequisite() << '\n';
    }
    for (const auto& c : courses_.courses) {
        if (!c.getPrerequisite().empty() && !courseIds.count(c.getPrerequisite())) {
            std::cout << "保存失败：课程先修引用不存在。\n"; return false;
        }
    }
    std::set<std::pair<std::string, std::string>> selected;
    for (const auto& e : records_) {
        if (!studentIds.count(e.getStudentId()) || !courseIds.count(e.getCourseId()) || e.getScore() < -1 || e.getScore() > 100 ||
            !selected.insert(std::make_pair(e.getStudentId(), e.getCourseId())).second || ++counts[e.getCourseId()] > capacities[e.getCourseId()]) {
            std::cout << "保存失败：选课引用、成绩、重复记录或容量非法。\n"; return false;
        }
        et << e.toLine() << '\n';
    }
    std::vector<SaveFile> files(3);
    files[0].name = path("students.txt"); files[0].text = st.str();
    files[1].name = path("courses.txt"); files[1].text = ct.str();
    files[2].name = path("enrollments.txt"); files[2].text = et.str();
    if (!writeFiles(files)) return false;
    std::cout << "保存成功：students.txt、courses.txt、enrollments.txt。\n";
    if (saveExtension_ && !saveExtension_()) {
        std::cout << "原三文件已保存，但扩展数据未全部保存，请查看具体错误并重试。\n";
        return false;
    }
    return true;
}

void FileManager::fileMenu() {
    for (;;) {
        std::cout << "\n===== 文件管理 =====\n1. 手动保存\n2. 重新加载\n0. 返回主菜单\n请选择：";
        std::string choice;
        if (!(std::cin >> choice)) return;
        if (choice == "0") return;
        if (choice == "1") saveAll();
        else if (choice == "2") {
            std::cout << "重新加载会替换当前内存数据，未保存的修改将丢失。输入 y 继续：";
            std::string confirm;
            if (!(std::cin >> confirm)) return;
            if (confirm == "y") loadAll(); else std::cout << "已取消重新加载。\n";
        } else std::cout << "无效选项，请输入0、1或2！\n";
    }
}

