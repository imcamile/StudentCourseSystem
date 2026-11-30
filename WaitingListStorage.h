#ifndef WAITING_LIST_STORAGE_H
#define WAITING_LIST_STORAGE_H

#include <string>
#include <vector>

struct WaitingEntry {
    unsigned long long sequence;
    std::string courseId;
    std::string studentId;
};

// 仅处理独立候补文件，不改原三份文件的格式或写入流程。
class WaitingListStorage {
public:
    static bool read(const std::string& filename, std::vector<WaitingEntry>& entries,
                     std::string& error);
    static bool write(const std::string& filename, const std::vector<WaitingEntry>& entries,
                      std::string& error);
};

#endif
