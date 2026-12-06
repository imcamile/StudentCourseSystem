#ifndef SCHEDULE_MANAGER_H
#define SCHEDULE_MANAGER_H
#include "CourseSchedule.h"
#include <map>
#include <vector>
#include <ostream>
class StudentManager;
class CourseManager;
class EnrollmentManager;

class ScheduleManager {
public:
    ScheduleManager(const StudentManager& students,const CourseManager& courses,
                    const EnrollmentManager& enrollments,const std::string& directory=".");
    void menu();
    bool checkSelection(const std::string& studentId,const std::string& courseId,std::string& error) const;
    bool hasUnscheduled(const std::string& studentId,const std::string& courseId) const;
    bool add(const CourseSchedule& slot,std::string& error);
    bool replace(const std::string& courseId,std::size_t index,const CourseSchedule& slot,std::string& error);
    bool erase(const std::string& courseId,std::size_t index,std::string& error);
    void removeByCourse(const std::string& courseId);
    std::vector<CourseSchedule> listByCourse(const std::string& courseId) const;
    void printCourse(const std::string& courseId,std::ostream& os) const;
    void printTimetable(const std::string& studentId,std::ostream& os) const;
    void printConflicts(const std::string& studentId,std::ostream& os) const;
    void printUnscheduled(std::ostream& os) const;
    bool prepareLoad();
    void commitLoad();
    bool saveAll();
private:
    typedef std::map<std::string,std::vector<CourseSchedule>> ScheduleMap;
    const StudentManager& students_;
    const CourseManager& courses_;
    const EnrollmentManager& enrollments_;
    std::string directory_;
    ScheduleMap schedules_;
    std::vector<CourseSchedule> staged_;
    bool prepared_;
    std::string path() const;
    bool validateChange(const std::string& courseId,const std::vector<CourseSchedule>& slots,std::string& error) const;
    std::string describe(const CourseSchedule& slot) const;
    std::size_t conflicts(const std::string& studentId,std::ostream& os) const;
};
#endif
