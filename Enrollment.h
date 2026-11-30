// ============================================================
// Enrollment.h
// 选课记录类：描述一条"学生-课程"选课记录，成绩挂在记录上
// 成果 B 负责模块：选课/退课、先修课检查、成绩录入、GPA/排名/分数段统计
// ============================================================
#ifndef ENROLLMENT_H
#define ENROLLMENT_H

#include <string>

class Enrollment {
public:
    // ---------- 构造与析构 ----------
    Enrollment();
    Enrollment(const std::string& studentId,
               const std::string& courseId,
               int score = -1);   // score = -1 表示成绩未录入

    // ---------- 基本访问器 ----------
    const std::string& getStudentId() const { return studentId_; }
    const std::string& getCourseId()  const { return courseId_;  }

    // 成绩：返回 -1 表示未录入
    int  getScore()   const { return score_; }
    bool hasScore()   const { return score_ >= 0; }

    // ---------- 成绩录入/修改 ----------
    // 仅接受 0~100 的整数；非法返回 false，且不改变原值
    bool setScore(int score);

    // ---------- 绩点换算 ----------
    // 90~100 -> 4，80~89 -> 3，70~79 -> 2，60~69 -> 1，<60 -> 0
    // 未录入成绩返回 -1.0
    double getGradePoint() const;

    // ---------- 序列化 ----------
    // 生成 enrollments.txt 中的一行：学号,课程号,成绩（未录入时成绩字段为空）
    std::string toLine() const;

    // 解析一行；字段缺失或数字非法返回 false（调用方负责跳过该行）
    static bool fromLine(const std::string& line, Enrollment& out);

private:
    std::string studentId_;   // 学号
    std::string courseId_;    // 课程号
    int         score_;       // 成绩，-1 表示未录入

    // 内部工具：判断字符串是否为合法整数
    static bool parseInt(const std::string& s, int& value);
};

#endif // ENROLLMENT_H


