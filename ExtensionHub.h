#ifndef EXTENSION_HUB_H
#define EXTENSION_HUB_H

#include "CourseAnalysis.h"

class StudentManager;
class CourseManager;
class EnrollmentManager;
class WaitingListManager;
class DataTools;

// 保留已验收模块，追加本次批准的课程候补入口。
class ExtensionHub {
public:
    ExtensionHub(const CourseManager& courses, const EnrollmentManager& enrollments);
    ExtensionHub(const StudentManager& students, const CourseManager& courses,
                 const EnrollmentManager& enrollments);
    void menu();
    void bindWaitingLists(WaitingListManager& manager);
    void bindDataTools(DataTools& tools);

private:
    CourseAnalysis courseAnalysis_;
    const CourseManager& courses_;
    const EnrollmentManager& enrollments_;
    const StudentManager* students_;
    WaitingListManager* waitingLists_ = nullptr;
    DataTools* dataTools_ = nullptr;
};

#endif
