#include "ScheduleManager.h"
#include "ScheduleStorage.h"
#include "Student.h"
#include "Course.h"
#include "EnrollmentManager.h"
#include <iomanip>
#include <iostream>
#include <limits>
#include <sstream>

namespace {
bool integer(int& value) {
    std::string text;
    if (!(std::cin>>text)) return false;
    bool valid=!text.empty();
    for (char c:text) if (c<'0' || c>'9') valid=false;
    std::istringstream in(text);
    if (valid && (in>>value)) return true;
    std::cin.ignore(std::numeric_limits<std::streamsize>::max(),'\n');
    std::cout<<"输入错误，请输入范围内的整数。\n";
    return false;
}
bool readSlot(const std::string& id,CourseSchedule& slot) {
    int day=0,begin=0,end=0;
    std::cout<<"请输入星期（1至7）：";
    if (!integer(day)) return false;
    std::cout<<"请输入开始节次（1至12）：";
    if (!integer(begin)) return false;
    std::cout<<"请输入结束节次（1至12）：";
    if (!integer(end)) return false;
    std::cin.ignore(std::numeric_limits<std::streamsize>::max(),'\n');
    std::cout<<"请输入地点（允许空格，输入-表示未指定）：";
    std::string place;
    if (!std::getline(std::cin,place)) return false;
    if (!place.empty() && place.back()=='\r') place.pop_back();
    const std::size_t first=place.find_first_not_of(" \t");
    place=first==std::string::npos?"":place.substr(first,place.find_last_not_of(" \t")-first+1);
    if (place=="-") place.clear();
    slot=CourseSchedule(id,day,begin,end,place);
    return true;
}
}
ScheduleManager::ScheduleManager(const StudentManager& students,const CourseManager& courses,
                                 const EnrollmentManager& enrollments,const std::string& directory)
    : students_(students),courses_(courses),enrollments_(enrollments),directory_(directory),prepared_(false) {}
std::string ScheduleManager::path() const {
    return directory_.empty()?"schedules.txt":directory_+"/schedules.txt";
}
std::vector<CourseSchedule> ScheduleManager::listByCourse(const std::string& id) const {
    const auto it=schedules_.find(id);
    return it==schedules_.end()?std::vector<CourseSchedule>():it->second;
}
std::string ScheduleManager::describe(const CourseSchedule& s) const {
    const Course* c=courses_.findById(s.getCourseId());
    const char* days[]={"","周一","周二","周三","周四","周五","周六","周日"};
    std::ostringstream out;
    out<<s.getCourseId()<<' '<<(c?c->getName():"(课程不存在)")<<' '
       <<days[s.getDay()]<<"第"<<s.getStartPeriod()<<'-'<<s.getEndPeriod()<<"节"
       <<" 地点："<<(s.getLocation().empty()?"未指定":s.getLocation());
    return out.str();
}
bool ScheduleManager::checkSelection(const std::string& sid,const std::string& cid,std::string& error) const {
    error.clear();
    if (!students_.findById(sid)) { error="学生不存在"; return false; }
    if (!courses_.findById(cid)) { error="课程不存在"; return false; }
    std::ostringstream details;
    for (const auto& e:enrollments_.listByStudent(sid)) {
        if (e.getCourseId()==cid) continue;
        for (const auto& a:listByCourse(cid))
            for (const auto& b:listByCourse(e.getCourseId()))
                if (a.conflictsWith(b)) details<<"\n  "<<describe(a)<<" 与 "<<describe(b);
    }
    if (!details.str().empty()) { error="课程时间冲突："+details.str(); return false; }
    return true;
}
bool ScheduleManager::hasUnscheduled(const std::string& sid,const std::string& cid) const {
    if (listByCourse(cid).empty()) return true;
    for (const auto& e:enrollments_.listByStudent(sid))
        if (listByCourse(e.getCourseId()).empty()) return true;
    return false;
}
bool ScheduleManager::validateChange(const std::string& id,const std::vector<CourseSchedule>& slots,std::string& error) const {
    error.clear();
    if (!courses_.findById(id)) { error="课程不存在"; return false; }
    for (std::size_t i=0;i<slots.size();++i) {
        if (slots[i].getCourseId()!=id) { error="修改不能改变课程号"; return false; }
        if (!slots[i].isValid(error)) return false;
        for (std::size_t j=0;j<i;++j)
            if (slots[i].conflictsWith(slots[j])) { error="同一课程时段重复或重叠"; return false; }
    }
    std::ostringstream affected;
    for (const auto& selected:enrollments_.listByCourse(id)) {
        for (const auto& e:enrollments_.listByStudent(selected.getStudentId())) {
            if (e.getCourseId()==id) continue;
            for (const auto& a:slots)
                for (const auto& b:listByCourse(e.getCourseId()))
                    if (a.conflictsWith(b))
                        affected<<"\n  学号 "<<selected.getStudentId()<<"："<<describe(a)<<" 与 "<<describe(b);
        }
    }
    if (!affected.str().empty()) { error="拒绝修改：将导致已选课学生时间冲突"+affected.str(); return false; }
    return true;
}
bool ScheduleManager::add(const CourseSchedule& slot,std::string& error) {
    auto trial=listByCourse(slot.getCourseId()); trial.push_back(slot);
    if (!validateChange(slot.getCourseId(),trial,error)) return false;
    schedules_[slot.getCourseId()]=trial; return true;
}
bool ScheduleManager::replace(const std::string& id,std::size_t index,const CourseSchedule& slot,std::string& error) {
    auto trial=listByCourse(id);
    if (index>=trial.size()) { error="时段序号不存在"; return false; }
    trial[index]=slot;
    if (!validateChange(id,trial,error)) return false;
    schedules_[id]=trial; return true;
}
bool ScheduleManager::erase(const std::string& id,std::size_t index,std::string& error) {
    error.clear();
    const auto found=schedules_.find(id);
    if (!courses_.findById(id)) { error="课程不存在"; return false; }
    if (found==schedules_.end() || index>=found->second.size()) { error="时段序号不存在"; return false; }
    found->second.erase(found->second.begin()+index);
    if (found->second.empty()) schedules_.erase(found);
    return true;
}
void ScheduleManager::removeByCourse(const std::string& id) {
    if (schedules_.erase(id)) std::cout<<"已清理课程 "<<id<<" 的时间安排。\n";
}
void ScheduleManager::printCourse(const std::string& id,std::ostream& os) const {
    if (!courses_.findById(id)) { os<<"课程不存在。\n"; return; }
    const auto slots=listByCourse(id);
    if (slots.empty()) { os<<"课程 "<<id<<" 未安排时间。\n"; return; }
    for (std::size_t i=0;i<slots.size();++i) os<<i+1<<". "<<describe(slots[i])<<'\n';
}
std::size_t ScheduleManager::conflicts(const std::string& sid,std::ostream& os) const {
    const auto selected=enrollments_.listByStudent(sid);
    std::size_t count=0;
    for (std::size_t i=0;i<selected.size();++i)
        for (std::size_t j=i+1;j<selected.size();++j)
            for (const auto& a:listByCourse(selected[i].getCourseId()))
                for (const auto& b:listByCourse(selected[j].getCourseId()))
                    if (a.conflictsWith(b)) { ++count; os<<"冲突："<<describe(a)<<" 与 "<<describe(b)<<'\n'; }
    return count;
}
void ScheduleManager::printConflicts(const std::string& sid,std::ostream& os) const {
    if (!students_.findById(sid)) { os<<"学生不存在。\n"; return; }
    const auto selected=enrollments_.listByStudent(sid);
    if (selected.empty()) { os<<"暂无选课记录。\n"; return; }
    if (!conflicts(sid,os)) os<<"已排课部分未发现时间冲突。\n";
    bool missing=false;
    for (const auto& e:selected)
        if (listByCourse(e.getCourseId()).empty()) {
            const Course* c=courses_.findById(e.getCourseId());
            os<<"未安排时间："<<e.getCourseId()<<' '<<(c?c->getName():"")<<'\n'; missing=true;
        }
    if (missing) os<<"存在未安排时间的课程，尚不能全面核验。\n";
}
void ScheduleManager::printTimetable(const std::string& sid,std::ostream& os) const {
    const Student* student=students_.findById(sid);
    if (!student) { os<<"学生不存在。\n"; return; }
    os<<"\n========== 个人课程表 ==========\n学号："<<sid<<"\n姓名："<<student->getName()<<'\n';
    const auto selected=enrollments_.listByStudent(sid);
    if (selected.empty()) { os<<"暂无选课记录。\n"; return; }
    // 格内只放ASCII课程号，以免中文宽度影响列对齐。
    os<<"Period  | Mon     | Tue     | Wed     | Thu     | Fri     | Sat     | Sun     |\n";
    for (int period=1;period<=12;++period) {
        const std::string label=std::to_string(period);
        os<<label<<std::string(8-label.size(),' ')<<'|';
        for (int day=1;day<=7;++day) {
            std::string cell="--"; int count=0;
            for (const auto& e:selected)
                for (const auto& slot:listByCourse(e.getCourseId()))
                    if (slot.getDay()==day && slot.getStartPeriod()<=period && period<=slot.getEndPeriod()) {
                        if (count==0) cell=e.getCourseId();
                        ++count;
                    }
            if (count>1) cell+='*';
            os<<' '<<cell<<std::string(8-cell.size(),' ')<<'|';
        }
        os<<'\n';
    }
    os<<"列：Mon周一 Tue周二 Wed周三 Thu周四 Fri周五 Sat周六 Sun周日；*表示该格多门课程。\n课程图例：\n";
    for (const auto& e:selected) printCourse(e.getCourseId(),os);
    printConflicts(sid,os);
}
void ScheduleManager::printUnscheduled(std::ostream& os) const {
    std::size_t count=0;
    for (const auto& c:courses_.getCourses())
        if (listByCourse(c.getId()).empty()) { ++count; os<<c.getId()<<' '<<c.getName()<<'\n'; }
    os<<"未安排时间课程："<<count<<"门。\n";
}
bool ScheduleManager::prepareLoad() {
    prepared_=false;
    std::vector<CourseSchedule> pending; std::string error;
    if (!ScheduleStorage::read(path(),pending,error)) { std::cout<<"排课加载失败："<<error<<'\n'; return false; }
    staged_.swap(pending); prepared_=true; return true;
}
void ScheduleManager::commitLoad() {
    if (!prepared_) return;
    ScheduleMap loaded; std::size_t count=0;
    for (const auto& s:staged_) {
        if (!courses_.findById(s.getCourseId())) { std::cout<<"跳过排课：课程不存在 "<<s.getCourseId()<<'\n'; continue; }
        bool overlap=false;
        for (const auto& existing:loaded[s.getCourseId()]) if (s.conflictsWith(existing)) overlap=true;
        if (overlap) { std::cout<<"跳过排课：同一课程时段重复或重叠 "<<s.getCourseId()<<'\n'; continue; }
        loaded[s.getCourseId()].push_back(s); ++count;
    }
    schedules_.swap(loaded); staged_.clear(); prepared_=false;
    std::cout<<"排课加载完成："<<count<<"个时段。\n";
    for (const auto& student:students_.getStudents()) {
        std::ostringstream details;
        if (conflicts(student.getId(),details))
            std::cout<<"提示：保留学生 "<<student.getId()<<" 的既有冲突选课，请人工处理。\n"<<details.str();
    }
}
bool ScheduleManager::saveAll() {
    std::vector<CourseSchedule> entries;
    for (const auto& item:schedules_)
        if (courses_.findById(item.first)) entries.insert(entries.end(),item.second.begin(),item.second.end());
    std::string error;
    if (!ScheduleStorage::write(path(),entries,error)) { std::cout<<"排课保存失败："<<error<<'\n'; return false; }
    std::cout<<"排课保存成功：schedules.txt，"<<entries.size()<<"个时段。\n"; return true;
}
void ScheduleManager::menu() {
    for (;;) {
        std::cout<<"\n===== 课程时间与个人课表 =====\n1. 设置课程上课时间\n2. 修改课程上课时间\n"
                 <<"3. 查询课程上课时间\n4. 删除课程时间安排\n5. 查看学生个人课程表\n"
                 <<"6. 检查学生课程时间冲突\n7. 查看未安排时间的课程\n0. 返回拓展菜单\n请选择：";
        int choice=0;
        if (!integer(choice)) { if (std::cin.eof()) return; continue; }
        if (choice==0) return;
        if (choice<1 || choice>7) { std::cout<<"无效选项，请输入0至7。\n"; continue; }
        if (choice==7) { printUnscheduled(std::cout); continue; }
        std::string id;
        std::cout<<(choice==5 || choice==6?"请输入学号：":"请输入课程号：");
        if (!(std::cin>>id)) return;
        if (choice==5) { printTimetable(id,std::cout); continue; }
        if (choice==6) { printConflicts(id,std::cout); continue; }
        if (!courses_.findById(id)) { std::cout<<"操作失败：课程不存在。\n"; continue; }
        if (choice==3) { printCourse(id,std::cout); continue; }
        std::size_t index=0; std::string error;
        if (choice==2 || choice==4) {
            const auto slots=listByCourse(id);
            printCourse(id,std::cout);
            if (slots.empty()) continue;
            std::cout<<"请输入时段序号（0返回；删除时输入"<<slots.size()+1<<"可清空本课程）：";
            int number=0;
            if (!integer(number)) { if (std::cin.eof()) return; continue; }
            if (number==0) continue;
            if (number<1 || static_cast<std::size_t>(number)>slots.size()+(choice==4?1:0)) {
                std::cout<<"操作失败：时段序号不存在。\n"; continue;
            }
            index=static_cast<std::size_t>(number-1);
            if (choice==4) {
                std::cout<<"输入 y 确认删除："; std::string confirm;
                if (!(std::cin>>confirm)) return;
                if (confirm!="y") { std::cout<<"已取消删除。\n"; continue; }
                if (index==slots.size()) { removeByCourse(id); std::cout<<"已清空课程时间安排。\n"; }
                else if (erase(id,index,error)) std::cout<<"时段删除成功。\n";
                else std::cout<<"操作失败："<<error<<'\n';
                continue;
            }
        }
        CourseSchedule slot(id,1,1,1,"");
        if (!readSlot(id,slot)) { if (std::cin.eof()) return; continue; }
        const bool ok=choice==1?add(slot,error):replace(id,index,slot,error);
        if (ok) std::cout<<"时间安排保存到内存成功，请通过文件管理保存或正常退出。\n";
        else std::cout<<"操作失败："<<error<<'\n';
    }
}
