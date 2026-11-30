#include "Course.h"
#include <iostream>
#include <sstream>
#include <limits>

namespace {
// 与文件保存规则一致，在写入内存前拒绝无法保存的名称。
bool isSafeName(const std::string& name) {
    return !name.empty() && name.find_first_of(",\r\n") == std::string::npos;
}
// 先读取完整字符串，再验证是否为整数，避免接受 2.5、5abc 等输入。
bool readInteger(int& value) {
    std::string raw;
    if (!(std::cin >> raw)) return false;
    std::istringstream in(raw);
    char extra;
    return (in >> value) && !(in >> extra);
}
}

// ==================== Course：课程数据 ====================
Course::Course(const std::string& id, const std::string& name, int credit,
               int capacity, const std::string& prerequisite)
    : id(id), name(name), credit(credit), capacity(capacity),
      prerequisite(prerequisite) {}

std::string Course::getId() const { return id; }
std::string Course::getName() const { return name; }
int Course::getCredit() const { return credit; }
int Course::getCapacity() const { return capacity; }
std::string Course::getPrerequisite() const { return prerequisite; }
void Course::setName(const std::string& value) { name = value; }
void Course::setCredit(int value) { credit = value; }
void Course::setCapacity(int value) { capacity = value; }

// ==================== CourseManager：业务逻辑 ====================
CourseManager::CourseManager(std::vector<Enrollment>& records)
    : enrollments(records) {}

bool CourseManager::isValidCourseId(const std::string& id) {
    if (id.size() != 5) return false;
    for (int i = 0; i < 2; ++i)
        if (id[i] < 'A' || id[i] > 'Z') return false;
    for (int i = 2; i < 5; ++i)
        if (id[i] < '0' || id[i] > '9') return false;
    return true;
}

int CourseManager::findCourse(const std::string& id) const {
    for (size_t i = 0; i < courses.size(); ++i)
        if (courses[i].getId() == id) return static_cast<int>(i);
    return -1;
}

bool CourseManager::isDuplicateCourseId(const std::string& id) const {
    return findCourse(id) != -1;
}

int CourseManager::getEnrollmentCount(const std::string& id) const {
    int count = 0;
    for (const Enrollment& record : enrollments)
        if (record.getCourseId() == id) ++count;
    return count;
}

void CourseManager::showCourseInfo(const Course& course) const {
    std::cout << "\n------------------------\n"
              << "课程号：" << course.getId() << '\n'
              << "课程名称：" << course.getName() << '\n'
              << "学分：" << course.getCredit() << '\n'
              << "容量：" << course.getCapacity() << '\n'
              << "已选人数：" << getEnrollmentCount(course.getId()) << '\n'
              << "先修课：" << (course.getPrerequisite().empty()
                              ? "无" : course.getPrerequisite()) << '\n'
              << "------------------------\n";
}

// 1. 录入课程
void CourseManager::addCourse() {
    std::string id, name, prerequisite;
    int credit = 0, capacity = 0;
    std::cout << "请输入课程号：";
    if (!(std::cin >> id)) return;
    if (!isValidCourseId(id)) {
        std::cout << "录入失败：课程号必须为两位大写字母加三位数字！\n";
        return;
    }
    if (isDuplicateCourseId(id)) {
        std::cout << "录入失败：课程号已存在！\n";
        return;
    }
    std::cout << "请输入课程名称：";
    if (!(std::cin >> name)) return;
    if (!isSafeName(name)) {
        std::cout << "录入失败：课程名称不能为空或包含逗号、换行！\n";
        if (!std::cin.eof())
            std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
        return;
    }
    std::cout << "请输入学分（1~6）：";
    if (!readInteger(credit) || credit < 1 || credit > 6) {
        std::cout << "录入失败：学分必须是1~6的整数！\n";
        return;
    }
    std::cout << "请输入容量（1~200）：";
    if (!readInteger(capacity) || capacity < 1 || capacity > 200) {
        std::cout << "录入失败：容量必须是1~200的整数！\n";
        return;
    }
    // cin >> 无法直接读入空字符串，用 - 表示空先修课。
    std::cout << "请输入先修课课程号（无则输入-）：";
    if (!(std::cin >> prerequisite)) return;
    if (prerequisite == "-") prerequisite.clear();
    if (!prerequisite.empty()) {
        if (prerequisite == id) {
            std::cout << "录入失败：先修课不能是课程自身！\n";
            return;
        }
        if (findCourse(prerequisite) == -1) {
            std::cout << "录入失败：先修课不存在！\n";
            return;
        }
    }
    courses.emplace_back(id, name, credit, capacity, prerequisite);
    std::cout << "课程录入成功！\n";
}

// 2. 删除课程
void CourseManager::deleteCourse() {
    std::string id;
    std::cout << "请输入要删除的课程号：";
    if (!(std::cin >> id)) return;
    int index = findCourse(id);
    if (index == -1) {
        std::cout << "删除失败：课程不存在！\n";
        return;
    }
    if (getEnrollmentCount(id) > 0) {
        std::cout << "删除失败：该课程已有选课记录，请先处理选课记录！\n";
        return;
    }
    // 附加一致性保护：避免其他课程保留无效的先修课编号。
    for (const Course& c : courses) {
        if (c.getPrerequisite() == id) {
            std::cout << "删除失败：该课程是 " << c.getId()
                      << " 的先修课，请先处理课程依赖！\n";
            return;
        }
    }
    showCourseInfo(courses[index]);
    std::cout << "输入 y 确认删除：";
    std::string confirm;
    if (!(std::cin >> confirm)) return;
    if (confirm != "y") {
        std::cout << "已取消删除。\n";
        return;
    }
    courses.erase(courses.begin() + index);
    std::cout << "课程删除成功！\n";
    if (deleteCallback_) deleteCallback_(id);
}

// 3. 修改课程（仅名称、学分、容量）
void CourseManager::modifyCourse() {
    std::string id, name;
    int credit = 0, capacity = 0;
    std::cout << "请输入要修改的课程号：";
    if (!(std::cin >> id)) return;
    int index = findCourse(id);
    if (index == -1) {
        std::cout << "修改失败：课程不存在！\n";
        return;
    }
    showCourseInfo(courses[index]);
    std::cout << "请输入新名称：";
    if (!(std::cin >> name)) return;
    if (!isSafeName(name)) {
        std::cout << "修改失败：课程名称不能为空或包含逗号、换行！\n";
        if (!std::cin.eof())
            std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
        return;
    }
    std::cout << "请输入新学分（1~6）：";
    if (!readInteger(credit) || credit < 1 || credit > 6) {
        std::cout << "修改失败：学分必须是1~6的整数！\n";
        return;
    }
    std::cout << "请输入新容量（1~200）：";
    if (!readInteger(capacity) || capacity < 1 || capacity > 200) {
        std::cout << "修改失败：容量必须是1~200的整数！\n";
        return;
    }
    const int count = getEnrollmentCount(id);
    if (capacity < count) {
        std::cout << "修改失败：已选人数为 " << count
                  << "，新容量不能小于已选人数！\n";
        return;
    }
    Course& course = courses[index];
    const int oldCapacity = course.getCapacity();
    course.setName(name);
    course.setCredit(credit);
    course.setCapacity(capacity);
    std::cout << "课程修改成功！\n";
    if (capacity > oldCapacity && capacityIncreaseCallback_)
        capacityIncreaseCallback_(id);
}

// 4. 查询课程
void CourseManager::queryCourse() {
    std::string id;
    std::cout << "请输入要查询的课程号：";
    if (!(std::cin >> id)) return;
    int index = findCourse(id);
    if (index == -1) {
        std::cout << "查询失败：没有找到该课程！\n";
        return;
    }
    showCourseInfo(courses[index]);
}

// 课程管理四项子菜单
void CourseManager::courseMenu() {
    while (true) {
        std::cout << "\n===== 课程管理 =====\n"
                  << "1. 录入课程\n"
                  << "2. 删除课程\n"
                  << "3. 修改课程\n"
                  << "4. 查询课程\n"
                  << "5. 批量录入课程\n"
                  << "0. 返回主菜单\n请选择：";
        int choice = 0;
        if (!readInteger(choice)) {
            if (std::cin.eof()) return;
            std::cout << "输入错误，请输入数字！\n";
            continue;
        }
        switch (choice) {
        case 1: addCourse(); break;
        case 2: deleteCourse(); break;
        case 3: modifyCourse(); break;
        case 4: queryCourse(); break;
        case 5: addCoursesBatch(); break;
        case 0: return;
        default: std::cout << "无效选项，请重新输入！\n"; break;
        }
    }
}



namespace {
std::string getValidCourseId() {
    std::string id;
    while (true) {
        std::cout << "请输入课程号（如CS101，输入q取消）：";
        if (!(std::cin >> id)) return "";
        if (id == "q" || id == "Q") return "";
        if (CourseManager::isValidCourseId(id)) return id;
        std::cout << "输入格式错误！必须为两位大写字母加三位数字，请重新输入。\n";
    }
}
int getValidInt(const std::string& prompt, int minVal, int maxVal) {
    std::string raw;
    int value;
    while (true) {
        std::cout << prompt;
        if (!(std::cin >> raw)) return -1;
        std::istringstream in(raw);
        char extra;
        if ((in >> value) && !(in >> extra) && value >= minVal && value <= maxVal) {
            return value;
        }
        std::cout << "输入非法！必须为 " << minVal << "~" << maxVal << " 的整数，请重新输入。\n";
    }
}
std::string getValidName(const std::string& prompt) {
    std::string name;
    while (true) {
        std::cout << prompt;
        if (!(std::cin >> name)) return "";
        if (isSafeName(name)) return name;
        std::cout << "输入非法！不能为空且不能包含逗号、换行，请重新输入。\n";
    }
}
}

void CourseManager::addCoursesBatch() {
    while (true) {
        std::string id = getValidCourseId();
        if (id.empty()) break; // 用户取消

        if (isDuplicateCourseId(id)) {
            std::cout << "录入失败：课程号已存在！\n";
            continue;
        }

        std::string name = getValidName("请输入课程名称：");
        int credit = getValidInt("请输入学分（1~6）：", 1, 6);
        if (credit == -1) break;
        int capacity = getValidInt("请输入容量（1~200）：", 1, 200);
        if (capacity == -1) break;

        std::string prerequisite;
        while (true) {
            std::cout << "请输入先修课课程号（无则输入-，输入q取消）：";
            if (!(std::cin >> prerequisite)) return;
            if (prerequisite == "q" || prerequisite == "Q") return;
            if (prerequisite == "-") { prerequisite.clear(); break; }
            if (prerequisite == id) {
                std::cout << "录入失败：先修课不能是课程自身！请重新输入。\n";
                continue;
            }
            if (findCourse(prerequisite) == -1) {
                std::cout << "录入失败：先修课不存在！请重新输入。\n";
                continue;
            }
            break;
        }

        courses.emplace_back(id, name, credit, capacity, prerequisite);
        std::cout << "课程 " << id << " 录入成功！\n";

        std::cout << "是否继续录入课程？(y继续，其他输入结束)：";
        std::string ans;
        if (!(std::cin >> ans)) return;
        if (ans != "y" && ans != "Y") break;
    }
}

bool CourseManager::importCourse(const std::string& id, const std::string& name,
                                 int credit, int capacity) {
    if (!isValidCourseId(id) || isDuplicateCourseId(id) || !isSafeName(name) ||
        credit < 1 || credit > 6 || capacity < 1 || capacity > 200) return false;
    courses.emplace_back(id, name, credit, capacity, "");
    return true;
}
