// ============================================================
// EnrollmentManager.cpp （修订版）
// ============================================================
#include "EnrollmentManager.h"
#include "Student.h"

#include "Course.h"
#include <algorithm>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <cmath>
#include <limits>
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

EnrollmentManager::EnrollmentManager(std::vector<Enrollment>& records,
                                     StudentManager& stuMgr,
                                     CourseManager& courseMgr)
    : records_(records), stuMgr_(stuMgr), courseMgr_(courseMgr) {}

// ---------------- 查询辅助 ----------------
const Enrollment* EnrollmentManager::find(const std::string& sid,
                                          const std::string& cid) const {
    for (const auto& e : records_)
        if (e.getStudentId() == sid && e.getCourseId() == cid)
            return &e;
    return nullptr;
}

int EnrollmentManager::countByCourse(const std::string& cid) const {
    int cnt = 0;
    for (const auto& e : records_)
        if (e.getCourseId() == cid) ++cnt;
    return cnt;
}

std::vector<Enrollment> EnrollmentManager::listByStudent(const std::string& sid) const {
    std::vector<Enrollment> result;
    for (const auto& e : records_)
        if (e.getStudentId() == sid) result.push_back(e);
    return result;
}

std::vector<Enrollment> EnrollmentManager::listByCourse(const std::string& cid) const {
    std::vector<Enrollment> result;
    for (const auto& e : records_)
        if (e.getCourseId() == cid) result.push_back(e);
    return result;
}

// ---------------- 选课 ----------------
bool EnrollmentManager::checkEnrollment(const std::string& studentId,
                                         const std::string& courseId,
                                         std::string& errMsg, bool ignoreCapacity) const {
    errMsg.clear();
    // 1. 学生存在（依赖 A 新增的 findById）
    if (stuMgr_.findById(studentId) == nullptr) {
        errMsg = "该学号不存在";
        return false;
    }
    // 2. 课程存在（依赖 A 新增的 findById）
    const Course* course = courseMgr_.findById(courseId);
    if (course == nullptr) {
        errMsg = "该课程号不存在";
        return false;
    }
    // 3. 容量未满
    if (!ignoreCapacity && countByCourse(courseId) >= course->getCapacity()) {
        errMsg = "课程容量已满";
        return false;
    }
    // 4. 未重复选
    if (find(studentId, courseId) != nullptr) {
        errMsg = "该生已选过此课程";
        return false;
    }
    // 5. 先修课已通过
    // 按值读取先修课程号，本次操作中使用。
    std::string pre = course->getPrerequisite();
    if (!pre.empty()) {
        const Enrollment* preRec = find(studentId, pre);
        if (preRec == nullptr || !preRec->hasScore() || preRec->getScore() < 60) {
            errMsg = "未通过先修课 " + pre;
            return false;
        }
    }

    // ignoreCapacity不绕过附加时间限制。
    if (additionalEnrollmentCheck_ &&
        !additionalEnrollmentCheck_(studentId, courseId, errMsg)) return false;
    return true;
}

bool EnrollmentManager::enroll(const std::string& studentId,
                               const std::string& courseId,
                               std::string& errMsg) {
    if (!checkEnrollment(studentId, courseId, errMsg)) return false;
    records_.emplace_back(studentId, courseId);   // 成绩默认 -1
    return true;
}

// ---------------- 退课 ----------------
bool EnrollmentManager::drop(const std::string& studentId,
                             const std::string& courseId,
                             bool confirmed,
                             std::string& errMsg) {
    errMsg.clear();
    for (auto it = records_.begin(); it != records_.end(); ++it) {
        if (it->getStudentId() == studentId && it->getCourseId() == courseId) {
            if (it->hasScore() && !confirmed) {
                errMsg = "该记录已有成绩，需确认后才能退课";
                return false;
            }
            const std::string droppedCourseId = it->getCourseId();
            records_.erase(it);
            if (dropCallback_) dropCallback_(droppedCourseId);
            return true;
        }
    }
    errMsg = "无此选课记录";
    return false;
}

// ---------------- 成绩录入 ----------------
bool EnrollmentManager::setScore(const std::string& studentId,
                                 const std::string& courseId,
                                 int score,
                                 std::string& errMsg) {
    errMsg.clear();
    for (auto& e : records_) {
        if (e.getStudentId() == studentId && e.getCourseId() == courseId) {
            if (!e.setScore(score)) {
                errMsg = "成绩必须在 0~100 之间";
                return false;
            }
            return true;
        }
    }
    errMsg = "该生未选此课程，不能录入成绩";
    return false;
}

// ---------------- GPA 加权 ----------------
double EnrollmentManager::calcGpa(const std::string& studentId,
                                  bool& hasAnyScore) const {
    double creditSum = 0.0;
    double pointSum  = 0.0;
    hasAnyScore = false;

    for (const auto& e : records_) {
        if (e.getStudentId() != studentId) continue;
        if (!e.hasScore()) continue;

        const Course* c = courseMgr_.findById(e.getCourseId());
        if (c == nullptr) continue;

        // [改] A 的 getCredit() 返回 int，此处隐式转换为 double，语义不变
        double credit = static_cast<double>(c->getCredit());
        creditSum += credit;
        pointSum  += e.getGradePoint() * credit;
        hasAnyScore = true;
    }

    if (creditSum <= 0.0) return 0.0;
    return pointSum / creditSum;
}

// ---------------- 排名 ----------------
void EnrollmentManager::printGpaRanking(std::ostream& os) const {
    struct Row { std::string id; std::string name; double gpa; };
    std::vector<Row> rows;
    std::vector<std::string> seen;

    for (const auto& e : records_) {
        const std::string& sid = e.getStudentId();
        if (std::find(seen.begin(), seen.end(), sid) != seen.end()) continue;
        seen.push_back(sid);

        bool hasAny = false;
        double gpa = calcGpa(sid, hasAny);
        if (!hasAny) continue;

        const Student* stu = stuMgr_.findById(sid);
        std::string name = stu ? stu->getName() : "(未知)";
        rows.push_back({sid, name, gpa});
    }

    if (rows.empty()) { os << "暂无已出成绩的学生\n"; return; }

    std::sort(rows.begin(), rows.end(), [](const Row& a, const Row& b) {
        if (a.gpa != b.gpa) return a.gpa > b.gpa;
        return a.id < b.id;
    });

    os << std::fixed << std::setprecision(2);
    os << "名次\t学号\t姓名\tGPA\n";
    for (size_t i = 0; i < rows.size(); ++i)
        os << (i + 1) << "\t" << rows[i].id << "\t"
           << rows[i].name << "\t" << std::round(rows[i].gpa * 100.0) / 100.0 << "\n";
}

// ---------------- 分数段 ----------------
void EnrollmentManager::printScoreDistribution(const std::string& courseId,
                                               std::ostream& os) const {
    const Course* course = courseMgr_.findById(courseId);
    if (course == nullptr) { os << "该课程号不存在\n"; return; }

    int cnt[5] = {0};
    for (const auto& e : records_) {
        if (e.getCourseId() != courseId || !e.hasScore()) continue;
        int s = e.getScore();
        if (s >= 90)      cnt[0]++;
        else if (s >= 80) cnt[1]++;
        else if (s >= 70) cnt[2]++;
        else if (s >= 60) cnt[3]++;
        else              cnt[4]++;
    }

    os << "课程 " << courseId << "（" << course->getName() << "）分数段：\n"
       << "90~100\t" << cnt[0] << " 人\n"
       << "80~89\t"  << cnt[1] << " 人\n"
       << "70~79\t"  << cnt[2] << " 人\n"
       << "60~69\t"  << cnt[3] << " 人\n"
       << "60 以下\t" << cnt[4] << " 人\n";
}

// ---------------- 课程统计（扩展） ----------------
void EnrollmentManager::printCourseStats(const std::string& courseId,
                                         std::ostream& os) const {
    const Course* course = courseMgr_.findById(courseId);
    if (course == nullptr) { os << "该课程号不存在\n"; return; }

    int sum = 0, cnt = 0, mx = -1, mn = 101;
    for (const auto& e : records_) {
        if (e.getCourseId() != courseId || !e.hasScore()) continue;
        int s = e.getScore();
        sum += s; cnt++;
        if (s > mx) mx = s;
        if (s < mn) mn = s;
    }

    if (cnt == 0) { os << "课程 " << courseId << " 暂无已出成绩记录\n"; return; }

    os << std::fixed << std::setprecision(2);
    os << "课程 " << courseId << "（" << course->getName() << "）统计：\n"
       << "已出成绩人数：" << cnt << "\n"
       << "平均分：" << static_cast<double>(sum) / cnt << "\n"
       << "最高分：" << mx << "\n"
       << "最低分：" << mn << "\n";
}

// ---------------- 统计与查询拓展 ----------------
void EnrollmentManager::printGpaDistribution(std::ostream& os) const {
    int bins[5] = {0}, missing = 0;
    for (const auto& student : stuMgr_.getStudents()) {
        bool hasScore = false;
        const double gpa = calcGpa(student.getId(), hasScore);
        if (!hasScore) { ++missing; continue; }
        const int index = gpa >= 4.0 ? 4 : static_cast<int>(gpa);
        ++bins[index];
    }
    const char* labels[] = {"[0.00,1.00)", "[1.00,2.00)", "[2.00,3.00)",
                            "[3.00,4.00)", "4.00"};
    int largest = 0;
    for (int n : bins) if (n > largest) largest = n;
    const int unit = largest > 50 ? (largest + 49) / 50 : 1;
    os << "GPA分布（只统计已出成绩学生，按未四舍五入的GPA分组）\n"
       << "每个#最多代表 " << unit << " 人，条形向上取整，准确人数见行末。\n";
    for (int i = 0; i < 5; ++i)
        os << labels[i] << " | " << std::string((bins[i] + unit - 1) / unit, '#')
           << " " << bins[i] << " 人\n";
    os << "未出成绩：" << missing << " 人（不计入分布）\n";
}

void EnrollmentManager::printStudentTypeCounts(std::ostream& os) const {
    int counts[3] = {0};
    const char* types[] = {"本科", "研究生", "助教"};
    for (const auto& student : stuMgr_.getStudents())
        for (int i = 0; i < 3; ++i)
            if (student.getType() == types[i]) { ++counts[i]; break; }
    os << "按学生类型统计（包括未选课、未出成绩学生）\n";
    for (int i = 0; i < 3; ++i) os << types[i] << "：" << counts[i] << " 人\n";
    os << "合计：" << stuMgr_.getStudents().size() << " 人\n";
}

void EnrollmentManager::printCourseStudents(const std::string& courseId,
                                           std::ostream& os) const {
    const Course* course = courseMgr_.findById(courseId);
    if (!course) { os << "该课程号不存在\n"; return; }
    std::vector<Enrollment> rows = listByCourse(courseId);
    std::sort(rows.begin(), rows.end(), [](const Enrollment& a, const Enrollment& b) {
        return a.getStudentId() < b.getStudentId();
    });
    os << "课程 " << courseId << "（" << course->getName() << "）学生名单\n";
    if (rows.empty()) { os << "该课程暂无选课学生\n"; return; }
    os << "学号\t姓名\t类型\t成绩\n";
    for (const auto& row : rows) {
        const Student* student = stuMgr_.findById(row.getStudentId());
        if (!student) continue;
        os << student->getId() << '\t' << student->getName() << '\t'
           << student->getType() << '\t';
        if (row.hasScore()) os << row.getScore(); else os << "未录入";
        os << '\n';
    }
    os << "选课人数：" << rows.size() << " 人\n";
}

void EnrollmentManager::printStudentsByScore(const std::string& courseId,
                                            int low, int high, std::ostream& os) const {
    if (low < 0 || high > 100 || low > high) {
        os << "筛选失败：区间须满足0 <= 最低分 <= 最高分 <= 100\n"; return;
    }
    if (!courseId.empty() && !courseMgr_.findById(courseId)) {
        os << "该课程号不存在\n"; return;
    }
    std::vector<Enrollment> rows;
    for (const auto& e : records_)
        if ((courseId.empty() || e.getCourseId() == courseId) && e.hasScore() &&
            e.getScore() >= low && e.getScore() <= high)
            rows.push_back(e);
    std::sort(rows.begin(), rows.end(), [](const Enrollment& a, const Enrollment& b) {
        if (a.getStudentId() != b.getStudentId()) return a.getStudentId() < b.getStudentId();
        return a.getCourseId() < b.getCourseId();
    });
    os << "成绩区间 [" << low << ',' << high << "]（包含两端），范围："
       << (courseId.empty() ? "全部课程" : courseId) << '\n';
    if (rows.empty()) { os << "未找到符合成绩区间的学生\n"; return; }
    os << "学号\t姓名\t类型\t课程号\t成绩\n";
    std::size_t students = 0;
    std::string previous;
    for (const auto& e : rows) {
        const Student* student = stuMgr_.findById(e.getStudentId());
        if (!student) continue;
        if (previous != student->getId()) { ++students; previous = student->getId(); }
        os << student->getId() << '\t' << student->getName() << '\t'
           << student->getType() << '\t' << e.getCourseId() << '\t' << e.getScore() << '\n';
    }
    os << "符合条件：" << students << " 名学生，" << rows.size() << " 条成绩记录\n";
}

namespace {
// 程序数据为UTF-8；转换为UTF-16后使用Windows中文拼音排序规则。
std::wstring nameForPinyinSort(const std::string& name) {
    const int count = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS,
                                         name.c_str(), -1, NULL, 0);
    if (count <= 1) return std::wstring();
    std::vector<wchar_t> buffer(static_cast<std::size_t>(count));
    if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, name.c_str(), -1,
                             &buffer[0], count)) return std::wstring();
    std::wstring key(&buffer[0]);
    // 常见多音姓按姓氏读音处理，仅改临时排序键，不改原姓名。
    const wchar_t* surnames = L"单曾解仇区查乐朴";
    const wchar_t* sounds   = L"山增谢求欧扎岳飘";
    const std::size_t pos = std::wstring(surnames).find(key[0]);
    if (pos != std::wstring::npos) key[0] = sounds[pos];
    return key;
}
}

void EnrollmentManager::printStudentsByName(std::ostream& os) const {
    struct Row { const Student* student; std::wstring key; std::vector<unsigned char> sortKey; };
    std::vector<Row> rows;
    for (const auto& student : stuMgr_.getStudents()) {
        Row row;
        row.student = &student;
        row.key = nameForPinyinSort(student.getName());
        if (row.key.empty()) {
            os << "姓名不是有效UTF-8，无法进行拼音排序，请检查数据编码。\n"; return;
        }
        // 0x0804是简体中文的拼音顺序，不是笔画顺序。
        const int size = LCMapStringW(0x0804, LCMAP_SORTKEY | NORM_IGNORECASE,
                                      row.key.c_str(), -1, NULL, 0);
        if (size <= 0) { os << "系统中文拼音排序不可用。\n"; return; }
        row.sortKey.resize(static_cast<std::size_t>(size));
        if (!LCMapStringW(0x0804, LCMAP_SORTKEY | NORM_IGNORECASE, row.key.c_str(), -1,
                          reinterpret_cast<wchar_t*>(&row.sortKey[0]), size)) {
            os << "系统中文拼音排序不可用。\n"; return;
        }
        rows.push_back(row);
    }
    if (rows.empty()) { os << "当前没有学生信息！\n"; return; }
    std::sort(rows.begin(), rows.end(), [](const Row& a, const Row& b) {
        if (a.sortKey != b.sortKey) return a.sortKey < b.sortKey;
        return a.student->getId() < b.student->getId();
    });
    os << "按姓名拼音首字母顺序排列（同首字母继续按拼音，同名按学号）\n"
       << "学号\t姓名\t类型\n";
    for (const auto& row : rows)
        os << row.student->getId() << '\t' << row.student->getName() << '\t'
           << row.student->getType() << '\n';
    os << "合计：" << rows.size() << " 人\n";
}

// ---------------- 控制台菜单：调用现有业务接口 ----------------
namespace {
bool readMenuInteger(int& value) {
    std::string raw;
    if (!(std::cin >> raw)) return false;
    if (raw.empty()) return false;
    for (char c : raw) if (c < '0' || c > '9') return false;
    std::istringstream in(raw);
    return static_cast<bool>(in >> value);
}
}
void EnrollmentManager::enrollmentMenu() {
    for (;;) {
        std::cout << "\n===== 选课与退课 =====\n1. 选课\n2. 退课\n3. 批量选课\n0. 返回主菜单\n请选择：";
        int choice;
        if (!readMenuInteger(choice)) {
            if (std::cin.eof()) return;
            std::cout << "输入错误，请输入整数！\n"; continue;
        }
        if (choice == 0) return;
        if (choice == 3) { enrollBatchMenu(); continue; }
        if (choice != 1 && choice != 2) { std::cout << "无效选项！\n"; continue; }
        std::string sid, cid, error;
        std::cout << "请输入学号和课程号：";
        if (!(std::cin >> sid >> cid)) return;
        if (choice == 1) {
            if (enroll(sid, cid, error)) std::cout << "选课成功！\n";
            else std::cout << "选课失败：" << error << "\n";
        } else {
            bool confirmed = false;
            const Enrollment* record = find(sid, cid);
            if (record && record->hasScore()) {
                std::cout << "该记录已有成绩：" << record->getScore() << "，输入 y 确认退课：";
                std::string answer;
                if (!(std::cin >> answer)) return;
                if (answer != "y") { std::cout << "已取消退课。\n"; continue; }
                confirmed = true;
            }
            if (drop(sid, cid, confirmed, error)) std::cout << "退课成功，名额已释放！\n";
            else std::cout << "退课失败：" << error << "\n";
        }
    }
}
void EnrollmentManager::gradeMenu() {
    for (;;) {
        std::cout << "\n===== 成绩录入 =====\n1. 录入或修改成绩\n2. 批量录入成绩\n0. 返回主菜单\n请选择：";
        int choice;
        if (!readMenuInteger(choice)) {
            if (std::cin.eof()) return;
            std::cout << "输入错误，请输入整数！\n"; continue;
        }
        if (choice == 0) return;
        if (choice == 2) { gradeBatchMenu(); continue; }
        if (choice != 1) { std::cout << "无效选项！\n"; continue; }
        std::string sid, cid, error;
        std::cout << "请输入学号和课程号：";
        if (!(std::cin >> sid >> cid)) return;
        std::cout << "请输入成绩（0~100的整数）：";
        int score;
        if (!readMenuInteger(score)) {
            if (std::cin.eof()) return;
            std::cout << "录入失败：成绩必须是0~100的整数！\n"; continue;
        }
        if (setScore(sid, cid, score, error)) std::cout << "成绩录入/修改成功！\n";
        else std::cout << "录入失败：" << error << "\n";
    }
}
void EnrollmentManager::statisticsMenu() {
    for (;;) {
        std::cout << "\n===== 统计报表与拓展查询 =====\n"
                  << "1. GPA与排名\n2. 课程分数段统计\n"
                  << "3. 课程平均/最高/最低分\n4. GPA分布字符条形图\n"
                  << "5. 按学生类型统计人数\n6. 按课程查询学生名单\n"
                  << "7. 按成绩区间筛选学生\n8. 按姓名拼音首字母排序\n"
                  << "0. 返回主菜单\n请选择：";
        int choice;
        if (!readMenuInteger(choice)) {
            if (std::cin.eof()) return;
            std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
            std::cout << "输入错误，请输入整数！\n"; continue;
        }
        if (choice == 0) return;
        if (choice == 1) { printGpaRanking(std::cout); continue; }
        if (choice == 4) { printGpaDistribution(std::cout); continue; }
        if (choice == 5) { printStudentTypeCounts(std::cout); continue; }
        if (choice == 8) { printStudentsByName(std::cout); continue; }
        if (choice != 2 && choice != 3 && choice != 6 && choice != 7) {
            std::cout << "无效选项！\n"; continue;
        }
        std::string cid;
        std::cout << (choice == 7 ? "请输入课程号（全部课程输入-）：" : "请输入课程号：");
        if (!(std::cin >> cid)) return;
        if (choice == 7) {
            int low, high;
            std::cout << "请输入最低分和最高分（0~100，包含两端）：";
            if (!readMenuInteger(low) || !readMenuInteger(high)) {
                if (std::cin.eof()) return;
                std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
                std::cout << "筛选失败：成绩区间必须为0~100的整数！\n"; continue;
            }
            printStudentsByScore(cid == "-" ? "" : cid, low, high, std::cout);
        } else if (choice == 2) printScoreDistribution(cid, std::cout);
        else if (choice == 3) printCourseStats(cid, std::cout);
        else printCourseStudents(cid, std::cout);
    }
}


void EnrollmentManager::enrollBatchMenu() {
    while (true) {
        std::string sid, cid, error;
        std::cout << "请输入学号和课程号（用空格隔开，输入q取消）：";
        if (!(std::cin >> sid)) return;
        if (sid == "q" || sid == "Q") break;
        if (!(std::cin >> cid)) return;

        if (enroll(sid, cid, error)) {
            std::cout << "选课成功！回显：学号 " << sid << " -> 课程 " << cid << "\n";
        } else {
            std::cout << "选课失败：" << error << "\n";
        }

        std::cout << "是否继续批量选课？(y继续，其他输入结束)：";
        std::string ans;
        if (!(std::cin >> ans)) return;
        if (ans != "y" && ans != "Y") break;
    }
}

void EnrollmentManager::gradeBatchMenu() {
    while (true) {
        std::string sid, cid, error;
        std::cout << "请输入学号和课程号（学号处输入q取消）：";
        if (!(std::cin >> sid)) return;
        if (sid == "q" || sid == "Q") return;
        if (!(std::cin >> cid)) return;
        int score = -1;
        while (true) {
            std::cout << "请输入成绩（0~100的整数）：";
            if (readMenuInteger(score) && score >= 0 && score <= 100) break;
            if (std::cin.eof()) return;
            std::cout << "输入非法！成绩必须是0~100的整数，请重新输入。\n";
        }
        if (setScore(sid, cid, score, error))
            std::cout << "成绩录入/修改成功！回显：学号 " << sid << " 课程 " << cid
                      << " 成绩 " << score << "\n";
        else std::cout << "录入失败：" << error << "\n";
        std::cout << "是否继续录入成绩？(y继续，其他输入结束)：";
        std::string answer;
        if (!(std::cin >> answer) || (answer != "y" && answer != "Y")) return;
    }
}
