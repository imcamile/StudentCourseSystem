#include "DataTools.h"
#include "Student.h"
#include "Course.h"
#include "EnrollmentManager.h"
#include "FileManager.h"
#include <cerrno>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <sstream>
#include <string>
#include <sys/stat.h>
#include <vector>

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
bool validUtf8(const std::string& text) {
    for (std::size_t i = 0; i < text.size();) {
        const unsigned char first = static_cast<unsigned char>(text[i]);
        if (first < 0x80) { ++i; continue; }
        std::size_t count;
        unsigned long code;
        if (first >= 0xC2 && first <= 0xDF) { count = 2; code = first & 0x1F; }
        else if (first >= 0xE0 && first <= 0xEF) { count = 3; code = first & 0x0F; }
        else if (first >= 0xF0 && first <= 0xF4) { count = 4; code = first & 0x07; }
        else return false;
        if (i + count > text.size()) return false;
        for (std::size_t j = 1; j < count; ++j) {
            const unsigned char next = static_cast<unsigned char>(text[i+j]);
            if ((next & 0xC0) != 0x80) return false;
            code = (code << 6) | (next & 0x3F);
        }
        if ((count == 3 && code < 0x800) || (count == 4 && code < 0x10000) ||
            (code >= 0xD800 && code <= 0xDFFF) || code > 0x10FFFF) return false;
        i += count;
    }
    return true;
}
bool integer(const std::string& text, int& value) {
    if (text.empty()) return false;
    for (char c : text) if (c < '0' || c > '9') return false;
    std::istringstream input(text);
    return static_cast<bool>(input >> value);
}
std::vector<std::string> fields(const std::string& line) {
    std::vector<std::string> result;
    std::size_t start = 0;
    for (;;) {
        const auto comma = line.find(',', start);
        result.push_back(trim(line.substr(start, comma-start)));
        if (comma == std::string::npos) return result;
        start = comma+1;
    }
}
bool readFile(const std::string& filename, std::string& content) {
    if (fileStatus(filename) != 1) return false;
    std::ifstream in(filename.c_str(), std::ios::binary);
    if (!in) return false;
    std::string loaded;
    char buffer[4096];
    while (in) {
        in.read(buffer, sizeof buffer);
        loaded.append(buffer, static_cast<std::size_t>(in.gcount()));
    }
    if (!in.eof()) return false;
    content.swap(loaded);
    return true;
}
// 只创建新输出；先写独立临时文件，不截断同名用户文件。
bool writeNewFile(const std::string& filename, const std::string& content, std::string& error) {
    const std::string temporary = filename + ".tmp";
    if (fileStatus(filename) != 0 || fileStatus(temporary) != 0) {
        error = "目标已存在、不可用或存在临时文件：" + filename;
        return false;
    }
    std::ofstream out(temporary.c_str(), std::ios::binary | std::ios::trunc);
    if (out) { out << content; out.close(); }
    if (!out) {
        std::remove(temporary.c_str());
        error = "无法完整写入：" + temporary;
        return false;
    }
    if (std::rename(temporary.c_str(), filename.c_str()) != 0) {
        std::remove(temporary.c_str());
        error = "无法安装输出文件：" + filename;
        return false;
    }
    return true;
}
}

DataTools::DataTools(StudentManager& students, CourseManager& courses,
                     EnrollmentManager& enrollments, FileManager& files)
    : students_(students), courses_(courses), enrollments_(enrollments), files_(files) {}

void DataTools::menu() {
    for (;;) {
        std::cout << "\n===== 数据工具 =====\n1. 从CSV批量导入\n2. 按学期归档备份\n"
                  << "3. 导出成绩单（TXT）\n0. 返回拓展菜单\n请选择：";
        std::string choice;
        if (!(std::cin >> choice)) return;
        if (choice == "0") return;
        if (choice == "1") importCSV();
        else if (choice == "2") archiveSemester();
        else if (choice == "3") exportTranscript();
        else {
            if (!std::cin.eof()) std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
            std::cout << "无效选项，请输入0至3！\n";
        }
    }
}

void DataTools::importCSV() {
    std::cout << "请输入要导入的CSV文件名（UTF-8，例如import.csv）：";
    std::string filename;
    if (!(std::cin >> filename)) return;
    if (fileStatus(filename) != 1) { std::cout << "导入失败：文件不存在或不是可读普通文件。\n"; return; }
    std::ifstream in(filename.c_str(), std::ios::binary);
    if (!in) { std::cout << "导入失败：无法打开文件。\n"; return; }
    std::size_t lineNumber=0, students=0, courses=0, records=0, skipped=0;
    std::string line;
    while (std::getline(in,line)) {
        ++lineNumber;
        if (lineNumber==1 && line.compare(0,3,"\xEF\xBB\xBF")==0) line.erase(0,3);
        line=trim(line);
        if (line.empty() || line[0]=='#') continue;
        std::string error;
        if (!validUtf8(line)) error="内容不是有效UTF-8";
        else if (line.find('"')!=std::string::npos) error="简易CSV不支持引号转义";
        const auto f=fields(line);
        if (error.empty()) {
            if (f[0]=="Student") {
                if (f.size()!=4) error="Student必须为4列";
                else if (!students_.importStudent(f[1],f[2],f[3])) error="学生字段非法或学号已存在";
                else ++students;
            } else if (f[0]=="Course") {
                int credit=0, capacity=0;
                if (f.size()!=5) error="Course必须为5列";
                else if (!integer(f[3],credit) || !integer(f[4],capacity)) error="学分或容量不是有效整数";
                else if (!courses_.importCourse(f[1],f[2],credit,capacity)) error="课程字段非法或课程号已存在";
                else ++courses;
            } else if (f[0]=="Enroll") {
                int score=0;
                if (f.size()!=4) error="Enroll必须为4列，空成绩仍须保留最后的逗号";
                else if (!f[3].empty() && (!integer(f[3],score) || score<0 || score>100))
                    error="成绩必须是0至100的整数或留空";
                else if (enrollments_.enroll(f[1],f[2],error)) {
                    if (!f[3].empty() && !enrollments_.setScore(f[1],f[2],score,error)) {
                        const std::string reason=error;
                        std::string ignored;
                        enrollments_.drop(f[1],f[2],true,ignored);
                        error=reason;
                    } else ++records;
                }
            } else error="未知记录类型，应为Student、Course或Enroll";
        }
        if (!error.empty()) {
            ++skipped;
            std::cout << "跳过第 " << lineNumber << " 行：" << error << '\n';
        }
    }
    if (in.bad() || (!in.eof() && in.fail()))
        std::cout << "导入读取中断，之前成功的记录已在内存中，未进行整文件回滚。\n";
    else std::cout << "导入完成！\n";
    std::cout << "成功导入学生：" << students << " 人\n成功导入课程：" << courses
              << " 门\n成功导入选课/成绩：" << records << " 条\n跳过非法/重复行：" << skipped << " 行\n";
}

void DataTools::archiveSemester() {
    std::cout << "请输入学期名称（仅英文字母、数字、下划线，例如2024_Fall）：";
    std::string semester;
    if (!(std::cin >> semester)) return;
    for (char c:semester) {
        if (!((c>='a'&&c<='z') || (c>='A'&&c<='Z') || (c>='0'&&c<='9') || c=='_')) {
            std::cout << "归档失败：学期名称只能包含英文字母、数字和下划线。\n"; return;
        }
    }
    const char* stems[]={"students","courses","enrollments","waitinglists","schedules"};
    std::vector<std::string> targets, contents;
    for (const char* stem:stems) {
        const std::string target=std::string(stem)+"_"+semester+".txt";
        if (fileStatus(target)!=0 || fileStatus(target+".tmp")!=0) {
            std::cout << "归档失败：同名目标已存在或不可用，不覆盖：" << target << '\n'; return;
        }
        targets.push_back(target);
    }
    if (!files_.saveAll()) { std::cout << "归档取消：当前数据未全部保存成功。\n"; return; }
    for (const char* stem:stems) {
        std::string content;
        if (!readFile(std::string(stem)+".txt",content)) {
            std::cout << "数据已保存，但归档读取失败：" << stem << ".txt\n"; return;
        }
        contents.push_back(content);
    }
    std::vector<std::string> created;
    for (std::size_t i=0;i<targets.size();++i) {
        std::string error;
        if (!writeNewFile(targets[i],contents[i],error)) {
            std::cout << "归档失败：" << error << '\n';
            for (const auto& name:created)
                if (std::remove(name.c_str())!=0) std::cout << "无法清理本次不完整归档，请检查：" << name << '\n';
            return;
        }
        created.push_back(targets[i]);
    }
    std::cout << "归档成功！已保存当前数据并生成五份备份：\n";
    for (const auto& name:targets) std::cout << name << '\n';
}

void DataTools::exportTranscript() {
    std::cout << "请输入学生学号（输入all导出所有学生）：";
    std::string targetId;
    if (!(std::cin >> targetId)) return;
    std::vector<const Student*> targets;
    if (targetId=="all" || targetId=="ALL")
        for (const Student& student:students_.getStudents()) targets.push_back(&student);
    else {
        const Student* student=students_.findById(targetId);
        if (!student) { std::cout << "未找到该学生！\n"; return; }
        targets.push_back(student);
    }
    if (targets.empty()) { std::cout << "当前没有学生数据可导出。\n"; return; }
    std::size_t written=0, skipped=0;
    for (const Student* student:targets) {
        const std::string filename="transcript_"+student->getId()+".txt";
        std::ostringstream content;
        content << "========== 成绩单 ==========\n学号：" << student->getId()
                << "\n姓名：" << student->getName() << "\n类型：" << student->getType() << '\n';
        std::size_t selected=0;
        bool valid=true;
        for (const Enrollment& e:enrollments_.getAll()) {
            if (e.getStudentId()!=student->getId()) continue;
            const Course* course=courses_.findById(e.getCourseId());
            if (!course) { valid=false; break; }
            ++selected;
            content << "----------------------------\n课程号：" << course->getId()
                    << "\n课程名称：" << course->getName() << "\n学分：" << course->getCredit() << "\n成绩：";
            if (e.hasScore()) content << e.getScore() << "\n绩点：" << e.getGradePoint() << '\n';
            else content << "未录入\n绩点：-\n";
        }
        if (!valid) { ++skipped; std::cout << "导出失败：选课记录引用无效课程，学号 " << student->getId() << '\n'; continue; }
        if (selected==0) content << "暂无选课记录。\n";
        bool any=false;
        const double gpa=enrollments_.getGpa(student->getId(),any);
        content << "============================\nGPA（已出成绩）：";
        if (any) content << std::fixed << std::setprecision(2) << std::round(gpa*100.0)/100.0 << '\n';
        else content << "暂无成绩\n";
        std::string error;
        if (!writeNewFile(filename,content.str(),error)) {
            ++skipped; std::cout << "跳过/导出失败：" << error << '\n';
        } else { ++written; std::cout << "已生成：" << filename << '\n'; }
    }
    std::cout << "导出完成，成功 " << written << " 份，跳过/失败 " << skipped << " 份。\n";
}
