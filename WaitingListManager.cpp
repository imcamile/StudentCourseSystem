#include "WaitingListManager.h"
#include "Student.h"
#include "Course.h"
#include "EnrollmentManager.h"
#include <algorithm>
#include <iostream>
#include <limits>
#include <set>
#include <utility>

WaitingListManager::WaitingListManager(StudentManager& students, CourseManager& courses,
                                       EnrollmentManager& enrollments, const std::string& directory)
    : students_(students), courses_(courses), enrollments_(enrollments), directory_(directory),
      lastSequence_(0), prepared_(false) {}

std::string WaitingListManager::path() const {
    return directory_.empty() ? "waitinglists.txt" : directory_ + "/waitinglists.txt";
}

bool WaitingListManager::prepareLoad() {
    prepared_ = false;
    std::vector<WaitingEntry> pending;
    std::string error;
    if (!WaitingListStorage::read(path(), pending, error)) {
        std::cout << "候补加载失败：" << error << '\n';
        return false;
    }
    staged_.swap(pending);
    prepared_ = true;
    return true;
}

void WaitingListManager::commitLoad() {
    if (!prepared_) return;
    std::stable_sort(staged_.begin(), staged_.end(), [](const WaitingEntry& a, const WaitingEntry& b) {
        return a.sequence < b.sequence;
    });
    std::map<std::string, std::deque<WaitingEntry>> loaded;
    std::set<unsigned long long> sequences;
    std::set<std::pair<std::string, std::string>> pairs;
    unsigned long long maximum = 0;
    std::size_t count = 0;
    for (const WaitingEntry& entry : staged_) {
        if (!students_.findById(entry.studentId) || !courses_.findById(entry.courseId) ||
            enrollments_.find(entry.studentId, entry.courseId)) {
            std::cout << "跳过候补序号 " << entry.sequence << "：学生/课程不存在或已正式选课。\n";
            continue;
        }
        const auto key = std::make_pair(entry.courseId, entry.studentId);
        if (sequences.count(entry.sequence) || pairs.count(key)) {
            std::cout << "跳过候补序号 " << entry.sequence << "：重复序号或重复申请。\n";
            continue;
        }
        sequences.insert(entry.sequence); pairs.insert(key);
        loaded[entry.courseId].push_back(entry);
        if (entry.sequence > maximum) maximum = entry.sequence;
        ++count;
    }
    queues_.swap(loaded); lastSequence_ = maximum;
    staged_.clear(); prepared_ = false;
    std::cout << "候补加载完成：" << count << "条申请，" << queues_.size() << "门课程。\n";
}

bool WaitingListManager::saveAll() {
    std::map<std::string, std::deque<WaitingEntry>> retained;
    std::vector<WaitingEntry> entries;
    std::size_t removed = 0;
    for (const auto& course : queues_) {
        for (const WaitingEntry& entry : course.second) {
            if (!students_.findById(entry.studentId) || !courses_.findById(entry.courseId) ||
                enrollments_.find(entry.studentId, entry.courseId)) { ++removed; continue; }
            retained[entry.courseId].push_back(entry);
            entries.push_back(entry);
        }
    }
    std::sort(entries.begin(), entries.end(), [](const WaitingEntry& a, const WaitingEntry& b) {
        return a.sequence < b.sequence;
    });
    std::string error;
    if (!WaitingListStorage::write(path(), entries, error)) {
        std::cout << "候补保存失败：" << error << '\n';
        return false;
    }
    queues_.swap(retained);
    if (removed) std::cout << "保存时清理过时候补：" << removed << "条。\n";
    std::cout << "候补保存成功：waitinglists.txt，" << entries.size() << "条申请。\n";
    return true;
}

bool WaitingListManager::isQueued(const std::string& studentId, const std::string& courseId) const {
    const auto found = queues_.find(courseId);
    if (found == queues_.end()) return false;
    for (const WaitingEntry& entry : found->second)
        if (entry.studentId == studentId) return true;
    return false;
}

bool WaitingListManager::apply(const std::string& studentId, const std::string& courseId,
                               std::string& error) {
    if (!enrollments_.checkEnrollment(studentId, courseId, error, true)) return false;
    if (isQueued(studentId, courseId)) { error = "该生已在该课程候补队列中"; return false; }
    const Course* course = courses_.findById(courseId);
    if (enrollments_.countByCourse(courseId) < course->getCapacity()) {
        error = "课程尚有空位，请通过原选课功能正常选课";
        return false;
    }
    if (lastSequence_ == std::numeric_limits<unsigned long long>::max()) {
        error = "申请序号已耗尽，无法继续申请";
        return false;
    }
    const unsigned long long sequence = lastSequence_ + 1;
    queues_[courseId].push_back({sequence, courseId, studentId});
    lastSequence_ = sequence;
    error.clear();
    std::cout << "候补申请成功：序号 " << sequence << "，当前排位 " << queues_[courseId].size() << "。\n";
    return true;
}

bool WaitingListManager::cancel(const std::string& studentId, const std::string& courseId) {
    auto found = queues_.find(courseId);
    if (found == queues_.end()) return false;
    for (auto it = found->second.begin(); it != found->second.end(); ++it) {
        if (it->studentId == studentId) {
            found->second.erase(it);
            if (found->second.empty()) queues_.erase(found);
            return true;
        }
    }
    return false;
}

void WaitingListManager::removeByStudent(const std::string& studentId) {
    std::size_t count = 0;
    for (auto it = queues_.begin(); it != queues_.end();) {
        const std::size_t oldSize = it->second.size();
        it->second.erase(std::remove_if(it->second.begin(), it->second.end(),
            [&studentId](const WaitingEntry& entry) { return entry.studentId == studentId; }), it->second.end());
        count += oldSize - it->second.size();
        if (it->second.empty()) it = queues_.erase(it); else ++it;
    }
    if (count) std::cout << "已清理该学生的候补申请：" << count << "条。\n";
}

void WaitingListManager::removeByCourse(const std::string& courseId) {
    const auto found = queues_.find(courseId);
    if (found == queues_.end()) return;
    const std::size_t count = found->second.size();
    queues_.erase(found);
    std::cout << "已清理该课程的候补申请：" << count << "条。\n";
}

void WaitingListManager::notifyVacancy(const std::string& courseId) const {
    const auto found = queues_.find(courseId);
    const Course* course = courses_.findById(courseId);
    if (found != queues_.end() && !found->second.empty() && course &&
        enrollments_.countByCourse(courseId) < course->getCapacity())
        std::cout << "课程 " << courseId << " 出现空余名额，仍有候补申请，请到候补菜单手动处理。\n";
}

void WaitingListManager::showCourse(const std::string& courseId) const {
    const Course* course = courses_.findById(courseId);
    if (!course) { std::cout << "查询失败：课程不存在！\n"; return; }
    const int selected = enrollments_.countByCourse(courseId);
    std::cout << "\n===== 课程候补名单 =====\n课程号：" << courseId
              << "\n课程名称：" << course->getName() << "\n容量：" << course->getCapacity()
              << "\n已选人数：" << selected << "\n空余名额：" << course->getCapacity() - selected << '\n';
    const auto found = queues_.find(courseId);
    if (found == queues_.end() || found->second.empty()) {
        std::cout << "该课程暂无候补申请。\n"; return;
    }
    std::size_t position = 0;
    for (const WaitingEntry& entry : found->second) {
        const Student* student = students_.findById(entry.studentId);
        std::string error;
        const bool eligible = enrollments_.checkEnrollment(entry.studentId, courseId, error, true);
        std::cout << "排位：" << ++position << " | 序号：" << entry.sequence
                  << " | 学号：" << entry.studentId << " | 姓名："
                  << (student ? student->getName() : "[学生已删除]")
                  << " | 当前资格：" << (eligible ? "待补录" : "失效：" + error) << '\n';
    }
    std::cout << "排位含尚未清理的失效记录，资格以手动处理时为准。\n";
}

void WaitingListManager::showPersonal(const std::string& studentId, bool positionOnly) const {
    if (!students_.findById(studentId)) { std::cout << "查询失败：学生不存在！\n"; return; }
    std::vector<WaitingEntry> entries;
    for (const auto& course : queues_)
        for (const WaitingEntry& entry : course.second)
            if (entry.studentId == studentId) entries.push_back(entry);
    std::sort(entries.begin(), entries.end(), [](const WaitingEntry& a, const WaitingEntry& b) {
        return a.sequence < b.sequence;
    });
    std::cout << (positionOnly ? "\n===== 个人候补排位 =====\n" : "\n===== 个人候补记录 =====\n");
    if (entries.empty()) { std::cout << "该学生暂无候补申请。\n"; return; }
    for (const WaitingEntry& entry : entries) {
        const Course* course = courses_.findById(entry.courseId);
        const auto found = queues_.find(entry.courseId);
        std::size_t position = 0;
        for (const WaitingEntry& other : found->second) {
            ++position;
            if (other.studentId == studentId) break;
        }
        std::string error;
        const bool eligible = enrollments_.checkEnrollment(studentId, entry.courseId, error, true);
        std::cout << "课程号：" << entry.courseId << " | 名称："
                  << (course ? course->getName() : "[课程已删除]")
                  << " | 序号：" << entry.sequence << " | 当前排位：" << position
                  << " | 当前资格：" << (eligible ? "待补录" : "失效：" + error) << '\n';
    }
    std::cout << "排位含尚未清理的失效记录，资格以手动处理时为准。\n";
}

void WaitingListManager::process(const std::string& courseId) {
    auto found = queues_.find(courseId);
    if (found == queues_.end() || found->second.empty()) {
        std::cout << "该课程暂无候补申请。\n"; return;
    }
    const Course* course = courses_.findById(courseId);
    if (course) showCourse(courseId);
    else std::cout << "课程已删除，待清理残留候补：" << found->second.size() << "条。\n";
    std::cout << "输入 y 确认本轮候补处理：";
    std::string answer;
    if (!(std::cin >> answer)) return;
    if (answer != "y") { std::cout << "已取消候补处理。\n"; return; }
    if (!course) { removeByCourse(courseId); return; }
    std::size_t promoted = 0, removed = 0;
    while (!found->second.empty()) {
        const WaitingEntry entry = found->second.front();
        std::string error;
        if (!enrollments_.checkEnrollment(entry.studentId, courseId, error, true)) {
            found->second.pop_front(); ++removed;
            std::cout << "移出失效候补 " << entry.studentId << "：" << error << '\n';
            continue;
        }
        if (enrollments_.countByCourse(courseId) >= course->getCapacity()) {
            std::cout << "课程容量已满，保留有效队首及后续候补。\n"; break;
        }
        if (!enrollments_.enroll(entry.studentId, courseId, error)) {
            std::cout << "补录失败，保留当前申请：" << error << '\n'; break;
        }
        found->second.pop_front(); ++promoted;
        std::cout << "候补补录成功：" << entry.studentId << " -> " << courseId << "，成绩未录入。\n";
    }
    if (found->second.empty()) queues_.erase(found);
    std::cout << "本轮补录 " << promoted << " 人，清理失效 " << removed << " 条。\n";
}

void WaitingListManager::menu() {
    for (;;) {
        std::cout << "\n===== 课程候补管理 =====\n1. 申请课程候补\n2. 取消候补申请\n"
                  << "3. 查询课程候补名单\n4. 查询个人候补记录\n5. 查询个人候补排位\n"
                  << "6. 处理候补学生\n0. 返回拓展菜单\n请选择：";
        std::string choice;
        if (!(std::cin >> choice)) return;
        if (choice == "0") return;
        if (choice != "1" && choice != "2" && choice != "3" && choice != "4" && choice != "5" && choice != "6") {
            if (!std::cin.eof()) std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
            std::cout << "无效选项，请输入0至6！\n"; continue;
        }
        if (choice == "3" || choice == "6") {
            std::cout << "请输入课程号：";
            std::string cid; if (!(std::cin >> cid)) return;
            if (choice == "3") showCourse(cid); else process(cid);
        } else if (choice == "4" || choice == "5") {
            std::cout << "请输入学生学号：";
            std::string sid; if (!(std::cin >> sid)) return;
            showPersonal(sid, choice == "5");
        } else {
            std::cout << "请输入学号和课程号：";
            std::string sid, cid; if (!(std::cin >> sid >> cid)) return;
            if (choice == "1") {
                std::string error;
                if (!apply(sid, cid, error)) std::cout << "候补申请失败：" << error << '\n';
            } else if (cancel(sid, cid)) std::cout << "候补申请已取消。\n";
            else std::cout << "取消失败：无此候补申请。\n";
        }
    }
}
