// ============================================================
// EnrollmentManager.h  （修订版，适配 A 的 Course/Student）
// ============================================================
#ifndef ENROLLMENT_MANAGER_H
#define ENROLLMENT_MANAGER_H

#include <vector>
#include <string>
#include <functional>
#include <ostream>
#include "Enrollment.h"

class StudentManager;   // A 提供，需含 findById
class CourseManager;    // A 提供，需含 findById
class Course;           // A 提供

class EnrollmentManager {
public:
     // 构造时注入共享记录 + 两个 Manager
    EnrollmentManager(std::vector<Enrollment>& records,
                      StudentManager& stuMgr,
                      CourseManager& courseMgr);
                      
    void enrollmentMenu();
    void gradeMenu();
    void enrollBatchMenu();
    void gradeBatchMenu();
    void statisticsMenu();

    // ---------------- 选课与退课 ----------------
    // 默认保留原全部检查；候补申请时只跳过容量检查，再独立要求课程已满。
    bool checkEnrollment(const std::string& studentId, const std::string& courseId,
                         std::string& errMsg, bool ignoreCapacity = false) const;
    // 可选附加选课检查：未绑定时保持原资格行为。
    void setAdditionalEnrollmentCheck(
        const std::function<bool(const std::string&, const std::string&, std::string&)>& check) {
        additionalEnrollmentCheck_ = check;
    }
    void setDropCallback(const std::function<void(const std::string&)>& callback) {
        dropCallback_ = callback;
    }
    bool enroll(const std::string& studentId, const std::string& courseId,
                std::string& errMsg);
    bool drop(const std::string& studentId, const std::string& courseId,
              bool confirmed, std::string& errMsg);

    // ---------------- 成绩录入 ----------------
    bool setScore(const std::string& studentId, const std::string& courseId,
                  int score, std::string& errMsg);

    // ---------------- 统计报表 ----------------
    void printGpaRanking(std::ostream& os) const;
    void printScoreDistribution(const std::string& courseId, std::ostream& os) const;
    void printCourseStats(const std::string& courseId, std::ostream& os) const;

    // 统计与查询拓展；只读报表，不修改学生和选课记录。
    void printGpaDistribution(std::ostream& os) const;
    void printStudentTypeCounts(std::ostream& os) const;
    void printCourseStudents(const std::string& courseId, std::ostream& os) const;
    void printStudentsByScore(const std::string& courseId, int low, int high,
                              std::ostream& os) const;
    void printStudentsByName(std::ostream& os) const;

    // ---------------- 供文件模块/菜单使用 ----------------
    const std::vector<Enrollment>& getAll() const { return records_; }
    void loadFrom(const std::vector<Enrollment>& records) { records_ = records; }
    void clear() { records_.clear(); }

    const Enrollment* find(const std::string& sid, const std::string& cid) const;
    int  countByCourse(const std::string& cid) const;
    std::vector<Enrollment> listByStudent(const std::string& sid) const;
    std::vector<Enrollment> listByCourse(const std::string& cid) const;

    // 只读访问原GPA计算，hasAnyScore用于区分无成绩与真实0绩点。
    double getGpa(const std::string& studentId, bool& hasAnyScore) const {
        return calcGpa(studentId, hasAnyScore);
    }

private:
    std::vector<Enrollment>& records_;   // [改] 引用，不拥有
    StudentManager& stuMgr_;
    CourseManager&  courseMgr_;

    std::function<void(const std::string&)> dropCallback_;
    std::function<bool(const std::string&, const std::string&, std::string&)> additionalEnrollmentCheck_;

    double calcGpa(const std::string& studentId, bool& hasAnyScore) const;
};

#endif

