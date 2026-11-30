#include "Enrollment.h"
#include <sstream>
#include <cctype>
#include <algorithm>

// ---------------- 构造 ----------------
Enrollment::Enrollment()
    : score_(-1) {}

Enrollment::Enrollment(const std::string& studentId,
                       const std::string& courseId,
                       int score)
    : studentId_(studentId),
      courseId_(courseId),
      score_(score) {}

// ---------------- 成绩录入 ----------------
bool Enrollment::setScore(int score) {
    if (score < 0 || score > 100) {
        return false;                 // 超出 0~100 范围，拒绝
    }
    score_ = score;                   // 允许修改已录入的成绩
    return true;
}

// ---------------- 绩点换算 ----------------
double Enrollment::getGradePoint() const {
    if (!hasScore()) {
        return -1.0;                  // 未录入成绩
    }
    if (score_ >= 90) return 4.0;
    if (score_ >= 80) return 3.0;
    if (score_ >= 70) return 2.0;
    if (score_ >= 60) return 1.0;
    return 0.0;
}

// ---------------- 序列化 ----------------
std::string Enrollment::toLine() const {
    std::ostringstream oss;
    oss << studentId_ << "," << courseId_ << ",";
    if (hasScore()) {
        oss << score_;
    }
    // 未录入成绩时成绩字段留空
    return oss.str();
}

// ---------------- 反序列化 ----------------
bool Enrollment::fromLine(const std::string& line, Enrollment& out) {
    std::string sid, cid, scoreStr;

    // 必须恰好三列；末尾逗号代表空成绩，缺列或多列均拒绝。
    const std::size_t first = line.find(',');
    if (first == std::string::npos) return false;
    const std::size_t second = line.find(',', first + 1);
    if (second == std::string::npos || line.find(',', second + 1) != std::string::npos)
        return false;
    sid = line.substr(0, first);
    cid = line.substr(first + 1, second - first - 1);
    scoreStr = line.substr(second + 1);

    // 去除两端空白
    auto trim = [](std::string& s) {
        s.erase(s.begin(), std::find_if(s.begin(), s.end(),
                 [](unsigned char c) { return !std::isspace(c); }));
        s.erase(std::find_if(s.rbegin(), s.rend(),
                 [](unsigned char c) { return !std::isspace(c); }).base(), s.end());
    };
    trim(sid);
    trim(cid);
    trim(scoreStr);

    // 学号、课程号不能为空
    if (sid.empty() || cid.empty()) {
        return false;
    }

    // 成绩字段为空 -> 未录入；否则必须为合法整数
    int score = -1;
    if (!scoreStr.empty()) {
        if (!parseInt(scoreStr, score)) {
            return false;             // 数字非法，跳过该行
        }
        if (score < 0 || score > 100) {
            return false;
        }
    }

    out = Enrollment(sid, cid, score);
    return true;
}

// ---------------- 工具：解析整数 ----------------
bool Enrollment::parseInt(const std::string& s, int& value) {
    if (s.empty()) return false;
    for (char c : s) if (c < '0' || c > '9') return false;
    std::istringstream iss(s);
    int v = 0;
    char extra = '\0';
    if (!(iss >> v)) return false;
    if (iss >> extra) return false;   // 存在多余字符，非法
    value = v;
    return true;
}


