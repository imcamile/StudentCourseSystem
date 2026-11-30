#ifndef STUDENT_H
#define STUDENT_H
#include <string>
#include <functional>
#include <vector>
#include "Enrollment.h"

// 学生实体；保留原字段与公开接口，不提供 setId。
class Student {
private:
    std::string id;
    std::string name;
    std::string type;
public:
    Student(const std::string& i, const std::string& n, const std::string& t);
    std::string getId() const;
    std::string getName() const;
    std::string getType() const;
    void setName(std::string n);
    void setType(std::string t);
};

class StudentManager {
    friend class FileManager; // 文件模块统一加载、替换集合，保留原管理器接口
private:
    std::vector<Student> students;
    // 引用 main 中的共享记录；该集合必须比本管理器存活更久。
    std::vector<Enrollment>& enrollments;
    std::function<void(const std::string&)> deleteCallback_;
public:
    // 指针只供本次操作使用；集合增删或重新加载后不可继续持有。
    const Student* findById(const std::string& id) const {
        for (const Student& s : students)
            if (s.getId() == id) return &s;
        return nullptr;
    }
    explicit StudentManager(std::vector<Enrollment>& records);
    const std::vector<Student>& getStudents() const { return students; }
    void setDeleteCallback(const std::function<void(const std::string&)>& callback) {
        deleteCallback_ = callback;
    }
    void studentMenu();
    bool isValidId(std::string id);
    bool isDuplicateId(std::string id);
    bool isValidType(std::string type);
    void addStudent();
    void addStudentsBatch();
    bool importStudent(const std::string& id, const std::string& name, const std::string& type);
    void deleteStudent();
    void modifyStudent();
    void queryStudent();
    void showStudentInfo(const Student& s);
    void showStudents();
};
#endif


