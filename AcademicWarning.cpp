#include "AcademicWarning.h"
#include "Student.h"
#include "Course.h"
#include "EnrollmentManager.h"
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <limits>
#include <sstream>

namespace {
enum class InputResult { Ok, Invalid, End };

InputResult readChoice(int& choice) {
    std::string text;
    if (!(std::cin >> text)) return InputResult::End;
    std::istringstream input(text);
    int parsed = 0;
    char extra;
    if (!(input >> parsed) || (input >> extra)) {
        if (!std::cin.eof())
            std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
        return InputResult::Invalid;
    }
    choice = parsed;
    return InputResult::Ok;
}

// 所有新输出的精度设置局限在本次调用，离开时恢复原流状态。
class StreamFormatGuard {
public:
    explicit StreamFormatGuard(std::ostream& os)
        : os_(os), flags_(os.flags()), precision_(os.precision()) {}
    ~StreamFormatGuard() { os_.flags(flags_); os_.precision(precision_); }
private:
    std::ostream& os_;
    std::ios::fmtflags flags_;
    std::streamsize precision_;
};
}

AcademicWarning::AcademicWarning(const StudentManager& students, const CourseManager& courses,
                                 const EnrollmentManager& enrollments)
    : students_(students), courses_(courses), enrollments_(enrollments) {}

bool AcademicWarning::analyze(const std::string& studentId, Analysis& result,
                               std::string& error) const {
    const Student* student = students_.findById(studentId);
    if (student == nullptr) {
        error = "查询失败：学生不存在！";
        return false;
    }
    Analysis current;
    current.id = student->getId();
    current.name = student->getName();
    current.type = student->getType();
    const std::vector<Enrollment> records = enrollments_.listByStudent(studentId);
    current.selected = static_cast<int>(records.size());
    for (const Enrollment& record : records) {
        const Course* course = courses_.findById(record.getCourseId());
        if (course == nullptr) {
            error = "分析失败：选课记录引用的课程不存在，请检查数据！";
            return false;
        }
        const int credit = course->getCredit();
        current.totalCredits += credit;
        if (!record.hasScore()) {
            ++current.pending;
            current.pendingCredits += credit;
            continue;
        }
        ++current.graded;
        if (record.getScore() >= 60) current.earnedCredits += credit;
        else {
            current.failedCredits += credit;
            current.failed.push_back({course->getId(), course->getName(),
                                      record.getScore(), credit});
        }
    }

    // 直接调用原算法的只读包装；不复制或重新定义GPA公式。
    current.gpa = enrollments_.getGpa(studentId, current.hasAnyScore);
    const std::size_t failures = current.failed.size();
    if (!current.hasAnyScore) current.level = Level::NoData;
    else if (current.gpa < 1.0 || failures >= 3) current.level = Level::Red;
    else if (current.gpa < 2.0 || failures == 2) current.level = Level::Orange;
    else if (current.gpa < 2.5 || failures == 1) current.level = Level::Yellow;
    else current.level = Level::Normal;
    result = current;
    error.clear();
    return true;
}

const char* AcademicWarning::levelName(Level level) {
    switch (level) {
    case Level::Normal: return "正常状态";
    case Level::Yellow: return "黄色预警";
    case Level::Orange: return "橙色预警";
    case Level::Red: return "红色预警";
    default: return "数据不足";
    }
}

void AcademicWarning::printAdvice(const Analysis& result, std::ostream& os) const {
    os << "学习建议：\n";
    switch (result.level) {
    case Level::NoData:
        os << "暂无足够成绩数据，暂不进行学业预警；请关注后续成绩录入。\n";
        break;
    case Level::Normal:
        os << "保持当前学习进度，继续巩固已学课程。\n";
        break;
    case Level::Yellow:
        os << "针对低分课程补强基础，关注后续成绩及GPA变化。\n";
        break;
    case Level::Orange:
        os << "制定复习计划，优先补强薄弱课程并处理未通过课程。\n";
        break;
    case Level::Red:
        os << "优先梳理未通过或低分课程，建议联系任课教师或学业指导人员制定学习计划。\n";
        break;
    }
    if (!result.failed.empty())
        os << "优先复习未通过课程，并关注后续课程的先修要求；重修安排以实际教学安排为准。\n";
    if (result.pending > 0)
        os << "另有 " << result.pending << " 门课程未出成绩，这些课程未计作挂科，待成绩录入后再分析。\n";
}

void AcademicWarning::printFailedCourses(const Analysis& result, std::ostream& os) const {
    os << "挂科课程：\n";
    if (result.failed.empty()) {
        os << "当前已出成绩课程中无挂科课程。\n";
        return;
    }
    for (const FailedCourse& course : result.failed)
        os << course.id << ' ' << course.name << " 成绩：" << course.score
           << " 学分：" << course.credit << '\n';
}

void AcademicWarning::printStudent(const std::string& studentId, bool failedOnly,
                                    std::ostream& os) const {
    Analysis result;
    std::string error;
    if (!analyze(studentId, result, error)) { os << error << '\n'; return; }
    StreamFormatGuard guard(os);
    os << std::fixed << std::setprecision(2)
       << (failedOnly ? "\n========= 挂科课程与学习建议 =========\n"
                      : "\n========= 学生学业分析 =========\n")
       << "学号：" << result.id << '\n'
       << "姓名：" << result.name << '\n'
       << "学生类型：" << result.type << '\n';
    if (!failedOnly) {
        os << "已选课程数量：" << result.selected << '\n'
           << "已出成绩课程数量：" << result.graded << '\n'
           << "未出成绩课程数量：" << result.pending << '\n'
           << "已选课程总学分：" << result.totalCredits << '\n'
           << "已获得学分：" << result.earnedCredits << '\n'
           << "尚未获得的学分：" << result.failedCredits + result.pendingCredits << '\n'
           << "挂科学分：" << result.failedCredits << '\n'
           << "待出成绩学分：" << result.pendingCredits << '\n';
    }
    os << "当前GPA：";
    if (result.hasAnyScore) os << std::round(result.gpa * 100.0) / 100.0 << '\n';
    else os << "暂无\n";
    os << "挂科课程数量：" << result.failed.size() << '\n'
       << "学业预警等级：" << levelName(result.level) << '\n'
       << "说明：预警为项目自定义规则，并非学校实际规定。\n";
    printFailedCourses(result, os);
    printAdvice(result, os);
}

void AcademicWarning::printList(bool warningsOnly, Level level, std::ostream& os) const {
    std::vector<Analysis> rows;
    for (const Student& student : students_.getStudents()) {
        Analysis result;
        std::string error;
        if (!analyze(student.getId(), result, error)) {
            os << "无法分析学生 " << student.getId() << "：" << error << '\n';
            continue;
        }
        if (warningsOnly ? result.level >= Level::Yellow : result.level == level)
            rows.push_back(result);
    }
    std::sort(rows.begin(), rows.end(), [](const Analysis& a, const Analysis& b) {
        if (a.level != b.level) return a.level > b.level;
        return a.id < b.id;
    });
    os << (warningsOnly ? "\n===== 全部学业预警学生 =====\n" : "\n===== 按预警等级筛选 =====\n");
    if (!warningsOnly) os << "筛选等级：" << levelName(level) << '\n';
    os << "说明：预警为项目自定义规则，并非学校实际规定。\n";
    if (rows.empty()) {
        os << (warningsOnly ? "暂无学业预警学生。\n" : "未找到该等级的学生。\n");
        return;
    }
    StreamFormatGuard guard(os);
    // 按UTF-8解码后的显示格数计算列宽，不使用字节数或制表符定位。
    const auto displayWidth = [](const std::string& text) -> std::size_t {
        std::size_t width = 0;
        for (std::size_t i = 0; i < text.size();) {
            const unsigned char first = static_cast<unsigned char>(text[i]);
            std::size_t count = 1;
            unsigned long code = first;
            if (first >= 0xC2 && first <= 0xDF) { count = 2; code = first & 0x1F; }
            else if (first >= 0xE0 && first <= 0xEF) { count = 3; code = first & 0x0F; }
            else if (first >= 0xF0 && first <= 0xF4) { count = 4; code = first & 0x07; }
            bool valid = i + count <= text.size();
            for (std::size_t j = 1; valid && j < count; ++j) {
                const unsigned char next = static_cast<unsigned char>(text[i + j]);
                if ((next & 0xC0) != 0x80) valid = false;
                else code = (code << 6) | (next & 0x3F);
            }
            if (!valid) { ++width; ++i; continue; }
            i += count;
            if ((code >= 0x0300 && code <= 0x036F) ||
                (code >= 0xFE00 && code <= 0xFE0F)) continue;
            const bool wide = (code >= 0x1100 && code <= 0x115F) ||
                (code >= 0x2E80 && code <= 0xA4CF) ||
                (code >= 0xAC00 && code <= 0xD7A3) ||
                (code >= 0xF900 && code <= 0xFAFF) ||
                (code >= 0xFE10 && code <= 0xFE19) ||
                (code >= 0xFE30 && code <= 0xFE6F) ||
                (code >= 0xFF01 && code <= 0xFF60) ||
                (code >= 0xFFE0 && code <= 0xFFE6) ||
                (code >= 0x1F300 && code <= 0x1FAFF) ||
                (code >= 0x20000 && code <= 0x3FFFD);
            width += wide ? 2 : 1;
        }
        return width;
    };

    std::vector<std::vector<std::string>> table;
    table.push_back({"学号", "姓名", "学生类型", "GPA", "挂科数量", "学业状态"});
    for (const Analysis& result : rows) {
        std::ostringstream gpa, failures;
        if (result.hasAnyScore)
            gpa << std::fixed << std::setprecision(2)
                << std::round(result.gpa * 100.0) / 100.0;
        else gpa << "暂无";
        failures << result.failed.size();
        table.push_back({result.id, result.name, result.type, gpa.str(),
                         failures.str(), levelName(result.level)});
    }
    std::size_t widths[6] = {0};
    for (const auto& line : table)
        for (std::size_t i = 0; i < 6; ++i)
            widths[i] = std::max(widths[i], displayWidth(line[i]));
    for (const auto& line : table) {
        for (std::size_t i = 0; i < 6; ++i) {
            os << line[i] << std::string(widths[i] - displayWidth(line[i]), ' ');
            if (i + 1 < 6) os << " | ";
        }
        os << '\n';
    }
    os << "合计：" << rows.size() << " 人\n";
}

void AcademicWarning::filterMenu() const {
    for (;;) {
        std::cout << "\n===== 选择预警等级 =====\n"
                  << "1. 正常\n2. 黄色\n3. 橙色\n4. 红色\n5. 数据不足\n"
                  << "0. 返回学业预警菜单\n请选择：";
        int choice = 0;
        const InputResult input = readChoice(choice);
        if (input == InputResult::End) return;
        if (input == InputResult::Invalid) { std::cout << "输入错误，请输入整数！\n"; continue; }
        if (choice == 0) return;
        const Level levels[] = {Level::Normal, Level::Yellow, Level::Orange, Level::Red, Level::NoData};
        if (choice < 1 || choice > 5) { std::cout << "无效选项，请输入0至5！\n"; continue; }
        printList(false, levels[choice - 1], std::cout);
    }
}

void AcademicWarning::menu() {
    for (;;) {
        std::cout << "\n===== 学生学业预警 =====\n"
                  << "1. 查询指定学生的学业情况\n2. 查看全部学业预警学生\n"
                  << "3. 按预警等级筛选学生\n4. 查看指定学生的挂科课程及学习建议\n"
                  << "0. 返回拓展菜单\n请选择：";
        int choice = 0;
        const InputResult input = readChoice(choice);
        if (input == InputResult::End) return;
        if (input == InputResult::Invalid) { std::cout << "输入错误，请输入整数！\n"; continue; }
        if (choice == 0) return;
        if (choice == 2) { printList(true, Level::NoData, std::cout); continue; }
        if (choice == 3) { filterMenu(); continue; }
        if (choice != 1 && choice != 4) { std::cout << "无效选项，请输入0至4！\n"; continue; }
        std::cout << "请输入学生学号：";
        std::string studentId;
        if (!(std::cin >> studentId)) return;
        printStudent(studentId, choice == 4, std::cout);
    }
}
