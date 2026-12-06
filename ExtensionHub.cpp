#include "ExtensionHub.h"
#include "AcademicWarning.h"
#include "WaitingListManager.h"
#include "DataTools.h"
#include "ScheduleManager.h"
#include "CourseRecommendation.h"
#include <iostream>
#include <limits>
#include <string>

ExtensionHub::ExtensionHub(const CourseManager& courses,
                           const EnrollmentManager& enrollments)
    : courseAnalysis_(courses, enrollments), courses_(courses),
      enrollments_(enrollments), students_(nullptr) {}

ExtensionHub::ExtensionHub(const StudentManager& students, const CourseManager& courses,
                           const EnrollmentManager& enrollments)
    : ExtensionHub(courses, enrollments) {
    students_ = &students;
}

void ExtensionHub::bindWaitingLists(WaitingListManager& manager) {
    waitingLists_ = &manager;
}

void ExtensionHub::bindDataTools(DataTools& tools) {
    dataTools_ = &tools;
}

void ExtensionHub::bindSchedules(ScheduleManager& manager) { schedules_ = &manager; }
void ExtensionHub::bindRecommendations(CourseRecommendation& recommendations) { recommendations_ = &recommendations; }

void ExtensionHub::menu() {
    for (;;) {
        std::cout << "\n===== 拓展功能 =====\n"
                  << "1. 课程成绩分析与字符可视化\n"
                  << "2. 学生学业预警\n"
                  << "3. 课程候补管理\n"
                  << "4. 课程时间与个人课表\n"
                  << "5. 智能选课推荐\n"
                  << "6. 数据工具\n"
                  << "0. 返回主菜单\n请选择：";
        std::string choice;
        if (!(std::cin >> choice)) return;
        if (choice == "0") return;
        if (choice == "4") {
            if (schedules_) schedules_->menu();
            else std::cout << "课程时间与课表不可用：未绑定排课管理器。\n";
            continue;
        }
        if (choice == "5") {
            if (recommendations_) recommendations_->menu();
            else std::cout << "推荐不可用：未绑定推荐模块。\n";
            continue;
        }
        if (choice == "6") {
            if (dataTools_ == nullptr) {
                std::cout << "数据工具不可用：未绑定数据工具模块。\n";
                continue;
            }
            dataTools_->menu();
            continue;
        }
        if (choice == "3") {
            if (waitingLists_ == nullptr) {
                std::cout << "课程候补不可用：未绑定候补管理器。\n";
                continue;
            }
            waitingLists_->menu();
            continue;
        }
        if (choice == "2") {
            if (students_ == nullptr) {
                std::cout << "学业预警不可用：未绑定学生管理器。\n";
                continue;
            }
            AcademicWarning warning(*students_, courses_, enrollments_);
            warning.menu();
            continue;
        }
        if (choice != "1") {
            if (!std::cin.eof())
                std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
            std::cout << "无效选项，请输入0、1、2、3、4、5或6！\n";
            continue;
        }
        std::cout << "请输入课程号：";
        std::string courseId;
        if (!(std::cin >> courseId)) return;
        courseAnalysis_.print(courseId, std::cout);
    }
}
