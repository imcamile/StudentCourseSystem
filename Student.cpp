#include "Student.h"
#include <iostream>
#include <limits>
#include <sstream>

namespace {
// 与文件保存规则一致，在写入内存前拒绝无法保存的名称。
bool isSafeName(const std::string& name) {
    return !name.empty() && name.find_first_of(",\r\n") == std::string::npos;
}
enum class StudentMenuInput { Ok, Invalid, End };

// 先读完整输入项，再验证整数，拒绝小数、混合字符和溢出。
StudentMenuInput readStudentMenuInteger(int& value) {
    std::string text;
    if (!(std::cin >> text)) return StudentMenuInput::End;

    std::istringstream input(text);
    int parsed = 0;
    char extra;
    if (!(input >> parsed) || (input >> extra)) {
        // 丢弃错误行剩余内容，避免被后续菜单误当作新操作。
        if (!std::cin.eof())
            std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
        return StudentMenuInput::Invalid;
    }
    value = parsed;
    return StudentMenuInput::Ok;
}
}
using namespace std;

Student::Student(const string& i, const string& n, const string& t)
    : id(i), name(n), type(t) {}
string Student::getId() const { return id; }
string Student::getName() const { return name; }
string Student::getType() const { return type; }
void Student::setName(string n) { name = n; }
void Student::setType(string t) { type = t; }

StudentManager::StudentManager(vector<Enrollment>& records)
    : enrollments(records) {}

bool StudentManager::isValidId(string id) {
        if (id.length() < 6 || id.length() > 10)
            return false;

        for (char c : id) {
            if (c < '0' || c > '9')
                return false;
        }

        return true;
    }

bool StudentManager::isDuplicateId(string id) {
        for (const Student& s : students) {
            if (s.getId() == id)
                return true;
        }

        return false;
    }

bool StudentManager::isValidType(string type) {
        return type == "本科" ||
               type == "研究生" ||
               type == "助教";
    }

// ==================== 1. 录入学生 ====================
void StudentManager::addStudent() {
    string id, name, type;

    cout << "请输入学号：";
    if (!(cin >> id)) return;

    if (!isValidId(id)) {
        cout << "录入失败：学号必须由6至10位数字组成！\n";
        return;
    }

    if (isDuplicateId(id)) {
        cout << "录入失败：该学号已存在！\n";
        return;
    }

    cout << "请输入姓名：";
    if (!(cin >> name)) return;
    if (!isSafeName(name)) {
        std::cout << "录入失败：姓名不能为空或包含逗号、换行！\n";
        if (!std::cin.eof())
            std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
        return;
    }

    cout << "请输入学生类型（本科/研究生/助教）：";
    if (!(cin >> type)) return;

    if (!isValidType(type)) {
        cout << "录入失败：学生类型不合法！\n";
        return;
    }

    Student s(id, name, type);
    students.push_back(s);

    cout << "学生录入成功！\n";
}

// ==================== 2. 删除学生 ====================
void StudentManager::deleteStudent() {
    string id;
    string confirm;

    cout << "请输入需要删除的学生学号：";
    if (!(cin >> id)) return;

    for (auto it = students.begin(); it != students.end(); ++it) {
        if (it->getId() == id) {

            // 删除前显示学生和选课信息
            showStudentInfo(*it);

            cout << "确认删除？输入y执行：";
            if (!(cin >> confirm)) return;

            if (confirm != "y") {
                cout << "已取消删除。\n";
                return;
            }

            // 删除该学生的选课记录
            for (auto e = enrollments.begin();
                 e != enrollments.end();) {

                if (e->getStudentId() == id)
                    e = enrollments.erase(e);
                else
                    ++e;
            }

            // 删除学生
            students.erase(it);

            cout << "学生删除成功！\n";
            if (deleteCallback_) deleteCallback_(id);
            return;
        }
    }

    cout << "删除失败：没有找到该学生！\n";
}

// ==================== 3. 修改学生 ====================
void StudentManager::modifyStudent() {
    string id, name, type;

    cout << "请输入需要修改的学生学号：";
    if (!(cin >> id)) return;

    for (Student& s : students) {
        if (s.getId() == id) {
            cout << "当前姓名：" << s.getName() << endl;
            cout << "当前类型：" << s.getType() << endl;

            cout << "请输入新姓名：";
            if (!(cin >> name)) return;
            if (!isSafeName(name)) {
                std::cout << "修改失败：姓名不能为空或包含逗号、换行！\n";
                if (!std::cin.eof())
                    std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
                return;
            }

            cout << "请输入新类型（本科/研究生/助教）：";
            if (!(cin >> type)) return;

            if (!isValidType(type)) {
                cout << "修改失败：学生类型不合法！\n";
                return;
            }

            s.setName(name);
            s.setType(type);

            cout << "学生信息修改成功！\n";
            return;
        }
    }

    cout << "修改失败：没有找到该学号！\n";
}

// ==================== 4. 查询学生 ====================
void StudentManager::queryStudent() {
    int choice;
    string keyword;
    bool found = false;

    cout << "\n===== 查询学生 =====\n";
    cout << "1. 按学号查询\n";
    cout << "2. 按姓名查询\n";
    cout << "请选择：";

    const StudentMenuInput input = readStudentMenuInteger(choice);
    if (input == StudentMenuInput::End) return;
    if (input == StudentMenuInput::Invalid) {
        cout << "输入错误，请输入整数！\n";
        return;
    }

    if (choice != 1 && choice != 2) {
        cout << "无效选项！\n";
        return;
    }

    cout << "请输入查询内容：";
    if (!(cin >> keyword)) return;

    for (const Student& s : students) {

        if ((choice == 1 && s.getId() == keyword) ||
            (choice == 2 &&
             s.getName().find(keyword) != string::npos)) {

            showStudentInfo(s);
            found = true;

            // 学号唯一，找到后即可结束
            if (choice == 1)
                break;
        }
    }

    if (!found)
        cout << "未找到符合条件的学生！\n";
}

// ==================== 显示学生详细信息 ====================
void StudentManager::showStudentInfo(const Student& s) {
    cout << "\n------------------------\n";
    cout << "学号：" << s.getId() << endl;
    cout << "姓名：" << s.getName() << endl;
    cout << "类型：" << s.getType() << endl;

    cout << "已选课程：\n";

    bool found = false;

    for (const Enrollment& e : enrollments) {
        if (e.getStudentId() == s.getId()) {
            cout << "课程号：" << e.getCourseId();

            if (e.getScore() == -1)
                cout << " 成绩：未录入\n";
            else
                cout << " 成绩：" << e.getScore() << endl;

            found = true;
        }
    }

    if (!found)
        cout << "暂无选课记录。\n";

    cout << "------------------------\n";
}

// ==================== 显示所有学生 ====================
void StudentManager::showStudents() {
    if (students.empty()) {
        cout << "当前没有学生信息！\n";
        return;
    }

    for (const Student& s : students) {
        cout << s.getId() << " "
             << s.getName() << " "
             << s.getType() << endl;
    }
}

// ==================== 学生管理子菜单 ====================
void StudentManager::studentMenu() {
    int choice;

    while (true) {
        cout << "\n===== 学生管理 =====\n";
        cout << "1. 录入学生\n";
        cout << "2. 删除学生\n";
        cout << "3. 修改学生\n";
        cout << "4. 查询学生\n";
        cout << "5. 批量录入学生\n";
        cout << "0. 返回主菜单\n";
        cout << "请选择：";

        const StudentMenuInput input = readStudentMenuInteger(choice);
        if (input == StudentMenuInput::End) return;
        if (input == StudentMenuInput::Invalid) {
            cout << "输入错误，请输入整数！\n";
            continue;
        }

        switch (choice) {
        case 1:
            addStudent();
            break;
        case 2:
            deleteStudent();
            break;
        case 3:
            modifyStudent();
            break;
        case 4:
            queryStudent();
            break;
        case 5:
            addStudentsBatch();
            break;
        case 0:
            return;
        default:
            cout << "无效选项，请重新输入！\n";
        }
    }
}






namespace {
std::string getValidStudentId(StudentManager& mgr) {
    std::string id;
    while (true) {
        std::cout << "请输入学号（6-10位数字，输入q取消）：";
        if (!(std::cin >> id)) return "";
        if (id == "q" || id == "Q") return "";
        if (!mgr.isValidId(id)) {
            std::cout << "格式错误！学号必须由6至10位数字组成，请重新输入。\n";
            continue;
        }
        if (mgr.isDuplicateId(id)) {
            std::cout << "录入失败：该学号已存在！请重新输入。\n";
            continue;
        }
        return id;
    }
}
std::string getValidStudentType(StudentManager& mgr) {
    std::string type;
    while (true) {
        std::cout << "请输入学生类型（本科/研究生/助教）：";
        if (!(std::cin >> type)) return "";
        if (mgr.isValidType(type)) return type;
        std::cout << "输入非法！类型只能是本科、研究生、助教，请重新输入。\n";
    }
}
}

void StudentManager::addStudentsBatch() {
    while (true) {
        string id = getValidStudentId(*this);
        if (id.empty()) break;

        string name;
        while (true) {
            cout << "请输入姓名：";
            if (!(cin >> name)) return;
            if (isSafeName(name)) break;
            cout << "录入失败：姓名不能为空或包含逗号、换行，请重新输入。\n";
        }

        string type = getValidStudentType(*this);
        if (type.empty()) break;

        students.push_back(Student(id, name, type));
        cout << "学生 " << name << " 录入成功！\n";

        cout << "是否继续录入学生？(y继续，其他输入结束)：";
        string ans;
        if (!(cin >> ans)) return;
        if (ans != "y" && ans != "Y") break;
    }
}

bool StudentManager::importStudent(const std::string& id, const std::string& name,
                                   const std::string& type) {
    if (!isValidId(id) || isDuplicateId(id) || !isValidType(type) || !isSafeName(name))
        return false;
    students.emplace_back(id, name, type);
    return true;
}
