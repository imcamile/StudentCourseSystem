#ifndef SCHEDULE_STORAGE_H
#define SCHEDULE_STORAGE_H
#include "CourseSchedule.h"
#include <vector>
class ScheduleStorage {
public:
    static bool read(const std::string& filename, std::vector<CourseSchedule>& entries, std::string& error);
    static bool write(const std::string& filename, const std::vector<CourseSchedule>& entries, std::string& error);
};
#endif
