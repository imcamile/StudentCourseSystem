#ifndef COURSE_H
#define COURSE_H

#include <string>
#include <functional>
#include <vector>
#include "Enrollment.h"

class Course {
private:
    std::string id;
    std::string name;
    int credit;
    int capacity;
    std::string prerequisite;

public:
    Course(const std::string& id, const std::string& name, int credit,
           int capacity, const std::string& prerequisite);

    std::string getId() const;
    std::string getName() const;
    int getCredit() const;
    int getCapacity() const;
    std::string getPrerequisite() const;

    void setName(const std::string& name);
    void setCredit(int credit);
    void setCapacity(int capacity);
};

class CourseManager {
    friend class FileManager; // 文件模块统一加载、替换集合，保留原管理器接口
private:
    std::vector<Course> courses;
    std::vector<Enrollment>& enrollments;
    std::function<void(const std::string&)> deleteCallback_;
    std::function<void(const std::string&)> capacityIncreaseCallback_;

    int findCourse(const std::string& id) const;
    int getEnrollmentCount(const std::string& id) const;
    bool isDuplicateCourseId(const std::string& id) const;
    void showCourseInfo(const Course& course) const;

public:
    const Course* findById(const std::string& id) const {
        const int index = findCourse(id);
        return index == -1 ? nullptr : &courses[index];
    }
    explicit CourseManager(std::vector<Enrollment>& records);

    void setDeleteCallback(const std::function<void(const std::string&)>& callback) {
        deleteCallback_ = callback;
    }
    void setCapacityIncreaseCallback(const std::function<void(const std::string&)>& callback) {
        capacityIncreaseCallback_ = callback;
    }
    static bool isValidCourseId(const std::string& id);
    void addCourse();
    void addCoursesBatch();
    bool importCourse(const std::string& id, const std::string& name, int credit, int capacity);
    void deleteCourse();
    void modifyCourse();
    void queryCourse();
    const std::vector<Course>& getCourses() const { return courses; }
    void courseMenu();
};

#endif


