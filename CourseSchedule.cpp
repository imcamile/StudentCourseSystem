#include "CourseSchedule.h"
#include "Course.h"

namespace {
bool validLocation(const std::string& text) {
    // 严格UTF-8，拒绝CSV分隔符及终端控制字符。
    for (std::size_t i=0; i<text.size();) {
        const unsigned char first=static_cast<unsigned char>(text[i]);
        if (first<0x80) {
            if (first<0x20 || first==0x7f || first==',') return false;
            ++i; continue;
        }
        std::size_t n; unsigned long code;
        if (first>=0xc2 && first<=0xdf) { n=2; code=first&0x1f; }
        else if (first>=0xe0 && first<=0xef) { n=3; code=first&0x0f; }
        else if (first>=0xf0 && first<=0xf4) { n=4; code=first&7; }
        else return false;
        if (i+n>text.size()) return false;
        for (std::size_t j=1; j<n; ++j) {
            const unsigned char next=static_cast<unsigned char>(text[i+j]);
            if ((next&0xc0)!=0x80) return false;
            code=(code<<6)|(next&0x3f);
        }
        if ((n==3 && code<0x800) || (n==4 && code<0x10000) ||
            (code>=0xd800 && code<=0xdfff) || code>0x10ffff ||
            (code>=0x80 && code<=0x9f) || code==0x2028 || code==0x2029) return false;
        i+=n;
    }
    return true;
}
}
CourseSchedule::CourseSchedule(const std::string& courseId,int day,int startPeriod,
                               int endPeriod,const std::string& location)
    : courseId_(courseId),day_(day),startPeriod_(startPeriod),endPeriod_(endPeriod),location_(location) {}
bool CourseSchedule::conflictsWith(const CourseSchedule& other) const {
    return day_==other.day_ && startPeriod_<=other.endPeriod_ && other.startPeriod_<=endPeriod_;
}
bool CourseSchedule::isValid(std::string& error) const {
    error.clear();
    if (!CourseManager::isValidCourseId(courseId_)) error="课程号格式非法";
    else if (day_<1 || day_>7 || startPeriod_<1 || endPeriod_>12 || startPeriod_>endPeriod_)
        error="星期须为1至7，节次须满足1 <= 开始 <= 结束 <= 12";
    else if (!validLocation(location_)) error="地点须为UTF-8，不能含逗号或控制字符";
    return error.empty();
}
