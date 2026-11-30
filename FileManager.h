#ifndef FILE_MANAGER_H
#define FILE_MANAGER_H
#include <string>
#include <functional>
#include <vector>
#include "Enrollment.h"
class StudentManager;
class CourseManager;
// 直接引用现有数据，不另建业务副本。
class FileManager {
public:
    FileManager(StudentManager& students, CourseManager& courses,
                std::vector<Enrollment>& records, const std::string& directory = ".");
    bool loadAll();
    bool saveAll();
    void fileMenu();
    // 可选扩展回调：未绑定时保持原三文件行为。
    void setExtensionCallbacks(const std::function<bool()>& prepareLoad,
                               const std::function<void()>& commitLoad,
                               const std::function<bool()>& save) {
        prepareExtensionLoad_ = prepareLoad;
        commitExtensionLoad_ = commitLoad;
        saveExtension_ = save;
    }
private:
    StudentManager& students_;
    CourseManager& courses_;
    std::vector<Enrollment>& records_;
    std::string directory_;
    std::function<bool()> prepareExtensionLoad_;
    std::function<void()> commitExtensionLoad_;
    std::function<bool()> saveExtension_;
    std::string path(const std::string& filename) const;
};
#endif

