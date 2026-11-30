#ifndef ACADEMIC_WARNING_H
#define ACADEMIC_WARNING_H

#include <ostream>
#include <string>
#include <vector>

class StudentManager;
class CourseManager;
class EnrollmentManager;

// 只读分析当前学期仍存在的记录；预警规则为项目自定义规则。
class AcademicWarning {
public:
    AcademicWarning(const StudentManager& students, const CourseManager& courses,
                    const EnrollmentManager& enrollments);
    void menu();

private:
    enum class Level { NoData, Normal, Yellow, Orange, Red };
    struct FailedCourse {
        std::string id, name;
        int score, credit;
    };
    struct Analysis {
        Analysis()
            : selected(0), graded(0), pending(0), totalCredits(0), earnedCredits(0),
              failedCredits(0), pendingCredits(0), gpa(0.0), hasAnyScore(false),
              level(Level::NoData) {}
        std::string id, name, type;
        int selected, graded, pending;
        int totalCredits, earnedCredits, failedCredits, pendingCredits;
        double gpa;
        bool hasAnyScore;
        Level level;
        std::vector<FailedCourse> failed;
    };

    const StudentManager& students_;
    const CourseManager& courses_;
    const EnrollmentManager& enrollments_;

    bool analyze(const std::string& studentId, Analysis& result, std::string& error) const;
    static const char* levelName(Level level);
    void printAdvice(const Analysis& result, std::ostream& os) const;
    void printFailedCourses(const Analysis& result, std::ostream& os) const;
    void printStudent(const std::string& studentId, bool failedOnly, std::ostream& os) const;
    void printList(bool warningsOnly, Level level, std::ostream& os) const;
    void filterMenu() const;
};

#endif
