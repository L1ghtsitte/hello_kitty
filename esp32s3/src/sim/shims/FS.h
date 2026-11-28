#pragma once
#include "Arduino.h"
#include <string>
#include <memory>
#include <cstdint>
#include <fstream>
/* host-backed File/FS: open() maps "<path>" to <g_simFsRoot>/<path> */
extern std::string g_simFsRoot;

namespace fs {

enum SeekMode { SeekSet = 0, SeekCur = 1, SeekEnd = 2 };

class File {
public:
    File() {}
    File(const std::string& hostPath, const char* mode, bool dir = false);
    operator bool() const { return ok_ || dir_; }
    size_t read(void* buf, size_t len);
    size_t write(const void* buf, size_t len);
    bool seek(uint32_t pos, int mode = SeekSet);
    uint32_t position();
    uint32_t size();
    bool isDirectory() const { return dir_; }
    const char* name() const { return name_.c_str(); }
    int available();
    void close();
private:
    std::shared_ptr<std::fstream> f_;
    std::string name_;
    std::string hostPath_;
    bool dir_ = false;
    bool ok_ = false;
};

class FS {
public:
    File open(const String& path, const char* mode = "r");
    File open(const char* path, const char* mode = "r");
    bool exists(const String& path) const;
};

/* mount-prefix normalization shared by the FS implementation */
static inline std::string simNormalize(const std::string& p) {
    return p.rfind("/fs/", 0) == 0 ? p.substr(3) : p;
}

class SDFS : public FS {};
}

/* firmware headers use bare File (fs::File alias on real Arduino) */
typedef fs::File File;
