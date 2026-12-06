#include "Student.h"
#include "Course.h"
#include "Enrollment.h"
#include "EnrollmentManager.h"
#include "FileManager.h"
#include "ExtensionHub.h"
#include "WaitingListManager.h"
#include "DataTools.h"
#include "ScheduleManager.h"
#include "CourseRecommendation.h"

#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace {
// 整个输入项必须是整数，不把3.5或3abc当成菜单选项3。
bool readInt(int& value) {
    std::string text;
    if (!(std::cin >> text)) return false;
    // 追加字母快捷键，原数字解析和readInt接口保留。
    if (text.size() == 1) {
        char key = text[0];
        if (key >= 'A' && key <= 'Z') key = static_cast<char>(key - 'A' + 'a');
        const std::string shortcuts = "scegrfqo";
        const std::size_t index = shortcuts.find(key);
        if (index != std::string::npos) {
            value = static_cast<int>(index) + 1;
            return true;
        }
    }
    std::istringstream input(text);
    char extra;
    return (input >> value) && !(input >> extra);
}
}

int main() {
#ifdef _WIN32
    SetConsoleCP(CP_UTF8);
    SetConsoleOutputCP(CP_UTF8);
#endif

    // 只创建一份选课集合，所有管理模块共用。
    std::vector<Enrollment> enrollments;
    StudentManager students(enrollments);
    CourseManager courses(enrollments);
    EnrollmentManager enrollmentManager(enrollments, students, courses);
    FileManager files(students, courses, enrollments);
    WaitingListManager waitingLists(students, courses, enrollmentManager);
    ScheduleManager schedules(students, courses, enrollmentManager);
    students.setDeleteCallback([&waitingLists](const std::string& id) {
        waitingLists.removeByStudent(id);
    });
    courses.setDeleteCallback([&waitingLists, &schedules](const std::string& id) {
        waitingLists.removeByCourse(id);
        schedules.removeByCourse(id);
    });
    courses.setCapacityIncreaseCallback([&waitingLists](const std::string& id) {
        waitingLists.notifyVacancy(id);
    });
    enrollmentManager.setDropCallback([&waitingLists](const std::string& id) {
        waitingLists.notifyVacancy(id);
    });
    enrollmentManager.setAdditionalEnrollmentCheck(
        [&schedules](const std::string& sid, const std::string& cid, std::string& error) {
            return schedules.checkSelection(sid, cid, error);
        });
    files.setExtensionCallbacks(
        [&waitingLists, &schedules]() {
            return waitingLists.prepareLoad() && schedules.prepareLoad();
        },
        [&waitingLists, &schedules]() {
            schedules.commitLoad();
            waitingLists.commitLoad();
        },
        [&waitingLists, &schedules]() {
            return waitingLists.saveAll() && schedules.saveAll();
        });

    // 启动自动加载；真正读取失败时停止，避免空数据覆盖原文件。
    if (!files.loadAll()) {
        std::cout << "启动加载失败，停止运行，避免覆盖原文件。\n";
        return 1;
    }

    DataTools dataTools(students, courses, enrollmentManager, files);
    ExtensionHub extensions(students, courses, enrollmentManager);
    extensions.bindWaitingLists(waitingLists);
    extensions.bindDataTools(dataTools);
    CourseRecommendation recommendations(students, courses, enrollmentManager, schedules);
    extensions.bindSchedules(schedules);
    extensions.bindRecommendations(recommendations);

    while (true) {
        std::cout << "\n===== 学生选课与成绩管理系统 =====\n"
                  << "1. 学生管理\n"
                  << "2. 课程管理\n"
                  << "3. 选课与退课\n"
                  << "4. 成绩录入\n"
                  << "5. 统计报表\n"
                  << "6. 文件管理\n"
                  << "7. 退出系统\n"
                  << "8. 拓展功能\n"
                  << "快捷键：s学生 c课程 e选课 g成绩 r统计 f文件 q退出 o拓展\n"
                  << "请选择：";

        int choice = 0;
        if (!readInt(choice)) {
            // 子菜单或主菜单遇到输入结束时，也尝试保存。
            if (std::cin.eof()) return files.saveAll() ? 0 : 1;
            std::cout << "输入错误，请输入整数！\n";
            continue;
        }

        switch (choice) {
        case 1: students.studentMenu(); break;
        case 2: courses.courseMenu(); break;
        case 3: enrollmentManager.enrollmentMenu(); break;
        case 4: enrollmentManager.gradeMenu(); break;
        case 5: enrollmentManager.statisticsMenu(); break;
        case 6: files.fileMenu(); break;
        case 7:
            // 保存成功才退出，失败则留在菜单，保留内存数据供重试。
            if (files.saveAll()) {
                std::cout << "已保存并退出。\n";
                return 0;
            }
            std::cout << "保存失败，仍留在主菜单，请处理后重试。\n";
            break;
        case 8:
            extensions.menu();
            break;
        default:
            std::cout << "无效选项，请输入1至8！\n";
        }
    }
}

