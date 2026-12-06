#include "ScheduleStorage.h"
#include <cerrno>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <sstream>
#include <sys/stat.h>

namespace {
int fileStatus(const std::string& name) {
#ifdef _WIN32
    struct _stat info;
    if (_stat(name.c_str(),&info)==0) return (info.st_mode&_S_IFREG)?1:-1;
#else
    struct stat info;
    if (stat(name.c_str(),&info)==0) return S_ISREG(info.st_mode)?1:-1;
#endif
    return errno==ENOENT?0:-1;
}
std::string trim(const std::string& s) {
    const std::size_t first=s.find_first_not_of(" \t\r\n");
    if (first==std::string::npos) return "";
    return s.substr(first,s.find_last_not_of(" \t\r\n")-first+1);
}
bool number(const std::string& s,int& v) {
    if (s.empty()) return false;
    for (char c:s) if (c<'0' || c>'9') return false;
    std::istringstream in(s);
    return static_cast<bool>(in>>v);
}
}
bool ScheduleStorage::read(const std::string& filename,std::vector<CourseSchedule>& entries,std::string& error) {
    error.clear();
    const int state=fileStatus(filename);
    if (state==0) {
        std::cout<<"排课文件不存在："<<filename<<"，按空安排加载。\n";
        entries.clear(); return true;
    }
    if (state<0) { error="路径不可访问或不是普通文件："+filename; return false; }
    std::ifstream in(filename.c_str(),std::ios::binary);
    if (!in) { error="无法打开排课文件："+filename; return false; }
    std::vector<CourseSchedule> loaded;
    std::string line; std::size_t row=0;
    while (std::getline(in,line)) {
        ++row;
        if (row==1 && line.compare(0,3,"\xEF\xBB\xBF")==0) line.erase(0,3);
        if (trim(line).empty()) continue;
        std::vector<std::string> f; std::size_t start=0;
        for (;;) {
            const std::size_t comma=line.find(',',start);
            f.push_back(trim(line.substr(start,comma-start)));
            if (comma==std::string::npos) break;
            start=comma+1;
        }
        int day=0,begin=0,end=0; std::string reason;
        if (f.size()!=5 || !number(f[1],day) || !number(f[2],begin) || !number(f[3],end))
            reason="必须为五列，星期和节次必须为整数";
        else {
            CourseSchedule slot(f[0],day,begin,end,f[4]);
            if (slot.isValid(reason)) loaded.push_back(slot);
        }
        if (!reason.empty()) std::cout<<"跳过 "<<filename<<" 第"<<row<<"行："<<reason<<"。\n";
    }
    if (in.bad() || (!in.eof() && in.fail())) { error="排课文件读取中断："+filename; return false; }
    entries.swap(loaded); return true;
}
bool ScheduleStorage::write(const std::string& filename,const std::vector<CourseSchedule>& entries,std::string& error) {
    error.clear();
    const std::string temporary=filename+".tmp",backup=filename+".bak";
    if (fileStatus(filename)<0 || fileStatus(temporary)!=0 || fileStatus(backup)!=0) {
        error="排课路径不可用或已有临时/备份文件："+filename; return false;
    }
    std::ostringstream text;
    for (std::size_t i=0;i<entries.size();++i) {
        const auto& s=entries[i];
        if (!s.isValid(error)) return false;
        for (std::size_t j=0;j<i;++j)
            if (entries[j].getCourseId()==s.getCourseId() && entries[j].conflictsWith(s)) {
                error="同一课程存在重复或重叠时段"; return false;
            }
        text<<s.getCourseId()<<','<<s.getDay()<<','<<s.getStartPeriod()<<','<<s.getEndPeriod()<<','<<s.getLocation()<<'\n';
    }
    std::ofstream out(temporary.c_str(),std::ios::binary|std::ios::trunc);
    if (out) { out<<text.str(); out.close(); }
    if (!out) { std::remove(temporary.c_str()); error="无法完整写入排课临时文件："+temporary; return false; }
    const bool original=fileStatus(filename)==1;
    if (original && std::rename(filename.c_str(),backup.c_str())!=0) {
        std::remove(temporary.c_str()); error="无法备份原排课文件："+filename; return false;
    }
    if (std::rename(temporary.c_str(),filename.c_str())!=0) {
        error="无法替换排课文件："+filename;
        if (original && std::rename(backup.c_str(),filename.c_str())!=0)
            error+="；恢复失败，请手动恢复 "+backup;
        std::remove(temporary.c_str()); return false;
    }
    if (original && std::remove(backup.c_str())!=0)
        std::cout<<"提示：排课已保存，但旧备份未清理："<<backup<<'\n';
    return true;
}
