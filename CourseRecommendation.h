#ifndef COURSE_RECOMMENDATION_H
#define COURSE_RECOMMENDATION_H
#include <string>
#include <vector>
#include <ostream>
class StudentManager;
class CourseManager;
class EnrollmentManager;
class ScheduleManager;
struct RecommendationRow {
    std::string courseId;
    int remaining;
    double score;
    bool incompleteTime;
};
class CourseRecommendation {
public:
    CourseRecommendation(const StudentManager& students,const CourseManager& courses,
                         const EnrollmentManager& enrollments,const ScheduleManager& schedules);
    // 只读：不生成选课或候补记录。
    bool collect(const std::string& studentId,std::vector<RecommendationRow>& rows,
                 std::vector<std::string>& waitingOpportunities,std::string& error) const;
    void print(const std::string& studentId,std::ostream& os) const;
    void menu() const;
private:
    const StudentManager& students_;
    const CourseManager& courses_;
    const EnrollmentManager& enrollments_;
    const ScheduleManager& schedules_;
};
#endif
