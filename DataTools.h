#ifndef DATA_TOOLS_H
#define DATA_TOOLS_H

class StudentManager;
class CourseManager;
class EnrollmentManager;
class FileManager;

// 新附件的数据工具独立接入，不替换原有拓展或候补模块。
class DataTools {
public:
    DataTools(StudentManager& students, CourseManager& courses,
              EnrollmentManager& enrollments, FileManager& files);
    void menu();

private:
    StudentManager& students_;
    CourseManager& courses_;
    EnrollmentManager& enrollments_;
    FileManager& files_;

    void importCSV();
    void archiveSemester();
    void exportTranscript();
};

#endif
