#include "CourseRecommendation.h"
#include "Student.h"
#include "Course.h"
#include "EnrollmentManager.h"
#include "ScheduleManager.h"
#include <algorithm>
#include <iomanip>
#include <iostream>
#include <limits>

CourseRecommendation::CourseRecommendation(const StudentManager& students,const CourseManager& courses,
                                           const EnrollmentManager& enrollments,const ScheduleManager& schedules)
    : students_(students),courses_(courses),enrollments_(enrollments),schedules_(schedules) {}
bool CourseRecommendation::collect(const std::string& sid,std::vector<RecommendationRow>& rows,
                                   std::vector<std::string>& waiting,std::string& error) const {
    rows.clear(); waiting.clear(); error.clear();
    if (!students_.findById(sid)) { error="学生不存在"; return false; }
    for (const auto& c:courses_.getCourses()) {
        const int remaining=c.getCapacity()-enrollments_.countByCourse(c.getId());
        if (c.getCapacity()<=0 || c.getCredit()<1 || c.getCredit()>6) continue;
        // 共用原资格接口；只在检查候补机会时跳过容量，不跳过先修和时间限制。
        if (!enrollments_.checkEnrollment(sid,c.getId(),error,remaining<=0)) continue;
        if (!schedules_.checkSelection(sid,c.getId(),error)) continue;
        if (remaining<=0) { waiting.push_back(c.getId()); continue; }
        const double score=60.0*c.getCredit()/6.0+40.0*remaining/c.getCapacity();
        rows.push_back({c.getId(),remaining,score,schedules_.hasUnscheduled(sid,c.getId())});
    }
    std::stable_sort(rows.begin(),rows.end(),[](const RecommendationRow& a,const RecommendationRow& b) {
        if (a.score!=b.score) return a.score>b.score;
        return a.courseId<b.courseId;
    });
    std::sort(waiting.begin(),waiting.end());
    error.clear(); return true;
}
void CourseRecommendation::print(const std::string& sid,std::ostream& os) const {
    std::vector<RecommendationRow> rows; std::vector<std::string> waiting; std::string error;
    if (!collect(sid,rows,waiting,error)) { os<<"推荐失败："<<error<<'\n'; return; }
    const Student* student=students_.findById(sid);
    const auto flags=os.flags(); const auto precision=os.precision();
    os<<"\n============ 智能选课推荐 ============\n学号："<<sid<<"\n姓名："<<student->getName()
      <<"\n评分：60 × 学分/6 + 40 × 剩余名额/容量（0至100分，同分按课程号升序）。\n"
      <<"说明：采用已有课程信息进行规则推荐，不推断兴趣、毕业学分或课程重要程度。\n";
    if (rows.empty()) os<<"暂无可正常选课的推荐课程。\n";
    for (std::size_t i=0;i<rows.size();++i) {
        const auto& row=rows[i]; const Course* c=courses_.findById(row.courseId);
        os<<"\n推荐课程"<<i+1<<"：\n课程号："<<row.courseId<<"\n课程名称："<<c->getName()
          <<"\n课程学分："<<c->getCredit()<<"\n剩余名额："<<row.remaining
          <<"\n先修课要求："<<(c->getPrerequisite().empty()?"无先修要求":"已满足（"+c->getPrerequisite()+"）")
          <<"\n时间冲突："<<(row.incompleteTime?"已排课部分无冲突；存在未安排时间课程，尚不能全面核验":"无")
          <<"\n推荐评分："<<std::fixed<<std::setprecision(2)<<row.score
          <<"\n推荐原因：满足原有选课条件，尚有名额；学分项 "<<60.0*c->getCredit()/6.0
          <<" 分，名额项 "<<40.0*row.remaining/c->getCapacity()<<" 分。\n";
    }
    if (!waiting.empty()) {
        os<<"\n容量已满，以下仅为候补机会（不能正常选课，未自动申请）：\n";
        for (const auto& id:waiting) {
            const Course* c=courses_.findById(id);
            os<<id<<' '<<c->getName();
            if (schedules_.hasUnscheduled(sid,id)) os<<"（存在未排时间课程，时间仍需核验）";
            os<<'\n';
        }
    }
    os<<"推荐仅供参考，请通过原选课或候补菜单自行确认操作。\n";
    os.flags(flags); os.precision(precision);
}
void CourseRecommendation::menu() const {
    for (;;) {
        std::cout<<"\n===== 智能选课推荐 =====\n1. 查询指定学生的推荐课程\n0. 返回拓展菜单\n请选择：";
        std::string choice;
        if (!(std::cin>>choice)) return;
        if (choice=="0") return;
        if (choice!="1") {
            std::cin.ignore(std::numeric_limits<std::streamsize>::max(),'\n');
            std::cout<<"无效选项，请输入0或1。\n"; continue;
        }
        std::cout<<"请输入学号："; std::string sid;
        if (!(std::cin>>sid)) return;
        print(sid,std::cout);
    }
}
