#ifndef WAITING_LIST_MANAGER_H
#define WAITING_LIST_MANAGER_H

#include "WaitingListStorage.h"
#include <deque>
#include <map>
#include <string>
#include <vector>

class StudentManager;
class CourseManager;
class EnrollmentManager;

class WaitingListManager {
public:
    WaitingListManager(StudentManager& students, CourseManager& courses,
                       EnrollmentManager& enrollments, const std::string& directory = ".");
    void menu();
    bool prepareLoad();
    void commitLoad();
    bool saveAll();
    void removeByStudent(const std::string& studentId);
    void removeByCourse(const std::string& courseId);
    void notifyVacancy(const std::string& courseId) const;

private:
    StudentManager& students_;
    CourseManager& courses_;
    EnrollmentManager& enrollments_;
    std::string directory_;
    std::map<std::string, std::deque<WaitingEntry>> queues_;
    std::vector<WaitingEntry> staged_;
    unsigned long long lastSequence_;
    bool prepared_;

    std::string path() const;
    bool isQueued(const std::string& studentId, const std::string& courseId) const;
    bool apply(const std::string& studentId, const std::string& courseId, std::string& error);
    bool cancel(const std::string& studentId, const std::string& courseId);
    void showCourse(const std::string& courseId) const;
    void showPersonal(const std::string& studentId, bool positionOnly) const;
    void process(const std::string& courseId);
};

#endif
