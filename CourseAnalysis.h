#ifndef COURSE_ANALYSIS_H
#define COURSE_ANALYSIS_H

#include <ostream>
#include <string>

class CourseManager;
class EnrollmentManager;

// 独立只读报表，复用现有课程和选课记录，不修改基础业务数据。
class CourseAnalysis {
public:
    CourseAnalysis(const CourseManager& courses, const EnrollmentManager& enrollments);
    void print(const std::string& courseId, std::ostream& os) const;

private:
    const CourseManager& courses_;
    const EnrollmentManager& enrollments_;
};

#endif
