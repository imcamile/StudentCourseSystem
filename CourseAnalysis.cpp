#include "CourseAnalysis.h"
#include "Course.h"
#include "EnrollmentManager.h"
#include <iomanip>
#include <vector>

CourseAnalysis::CourseAnalysis(const CourseManager& courses,
                               const EnrollmentManager& enrollments)
    : courses_(courses), enrollments_(enrollments) {}

void CourseAnalysis::print(const std::string& courseId, std::ostream& os) const {
    const Course* course = courses_.findById(courseId);
    if (course == nullptr) {
        os << "分析失败：该课程号不存在！\n";
        return;
    }

    const std::vector<Enrollment> records = enrollments_.listByCourse(courseId);
    int graded = 0, sum = 0, highest = -1, lowest = 101;
    int passed = 0, failed = 0, excellent = 0;
    int bins[5] = {0};
    for (const Enrollment& record : records) {
        // 未录入成绩不视为零分，也不进入任何成绩分段或比率分母。
        if (!record.hasScore()) continue;
        const int score = record.getScore();
        ++graded;
        sum += score;
        if (score > highest) highest = score;
        if (score < lowest) lowest = score;
        if (score >= 60) ++passed; else ++failed;
        if (score >= 90) ++excellent;
        if (score >= 90) ++bins[0];
        else if (score >= 80) ++bins[1];
        else if (score >= 70) ++bins[2];
        else if (score >= 60) ++bins[3];
        else ++bins[4];
    }

    os << "\n======== 课程成绩分析 ========\n"
       << "课程号：" << course->getId() << '\n'
       << "课程名称：" << course->getName() << '\n'
       << "已选课人数：" << records.size() << " 人\n"
       << "已录入成绩人数：" << graded << " 人\n"
       << "未录入成绩人数：" << records.size() - graded << " 人\n"
       << "及格人数：" << passed << " 人\n"
       << "挂科人数：" << failed << " 人\n"
       << "优秀人数：" << excellent << " 人\n";

    int largest = 0;
    for (int count : bins) if (count > largest) largest = count;
    // 使用统一的每格人数，保证各档条形不超过40个#。
    const int unit = largest > 40 ? (largest + 39) / 40 : 1;
    const char* labels[] = {"90-100", "80-89 ", "70-79 ", "60-69 ", "0-59  "};
    os << "\n成绩分布（仅计已录入成绩）\n"
       << "每个#最多代表 " << unit << " 人，条形向上取整，准确人数见行末。\n";
    for (int i = 0; i < 5; ++i) {
        const int width = (bins[i] + unit - 1) / unit;
        os << labels[i] << " | " << std::string(width, '#')
           << std::string(40 - width, ' ') << " " << bins[i] << " 人\n";
    }

    if (graded == 0) {
        os << "暂无成绩数据。\n"
           << "课程平均分：暂无成绩数据\n"
           << "课程最高分：暂无成绩数据\n"
           << "课程最低分：暂无成绩数据\n"
           << "及格率：暂无成绩数据\n"
           << "挂科率：暂无成绩数据\n"
           << "优秀率：暂无成绩数据\n";
        return;
    }

    // 只在本次报表内设置精度，避免影响随后调用的原有报表。
    const std::ios::fmtflags flags = os.flags();
    const std::streamsize precision = os.precision();
    os << std::fixed << std::setprecision(2)
       << "课程平均分：" << static_cast<double>(sum) / graded << '\n'
       << "课程最高分：" << highest << '\n'
       << "课程最低分：" << lowest << '\n'
       << "及格率：" << 100.0 * passed / graded << "%\n"
       << "挂科率：" << 100.0 * failed / graded << "%\n"
       << "优秀率：" << 100.0 * excellent / graded << "%\n";
    os.flags(flags);
    os.precision(precision);
}
