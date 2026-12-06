#ifndef COURSE_SCHEDULE_H
#define COURSE_SCHEDULE_H
#include <string>

// 独立的课程时间值对象，不改变Course及原三表。
class CourseSchedule {
public:
    CourseSchedule(const std::string& courseId, int day, int startPeriod,
                   int endPeriod, const std::string& location);
    const std::string& getCourseId() const { return courseId_; }
    int getDay() const { return day_; }
    int getStartPeriod() const { return startPeriod_; }
    int getEndPeriod() const { return endPeriod_; }
    const std::string& getLocation() const { return location_; }
    bool conflictsWith(const CourseSchedule& other) const;
    bool isValid(std::string& error) const;
private:
    std::string courseId_;
    int day_, startPeriod_, endPeriod_;
    std::string location_;
};
#endif
