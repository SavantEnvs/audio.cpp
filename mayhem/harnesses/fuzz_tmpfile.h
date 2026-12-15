// Per-input scratch file for path-only APIs: created with mkstemps() under $TMPDIR
// (fallback /tmp), removed when the guard goes out of scope.
#pragma once
#include <cstdint>
#include <cstdlib>
#include <string>
#include <unistd.h>

class FuzzTempFile {
public:
    FuzzTempFile(const uint8_t * data, size_t size, const char * suffix) {
        const char * dir = std::getenv("TMPDIR");
        path_ = std::string(dir && *dir ? dir : "/tmp") + "/audiocpp_fuzz_XXXXXX" + suffix;
        int fd = mkstemps(&path_[0], static_cast<int>(std::string(suffix).size()));
        if (fd < 0) { path_.clear(); return; }
        size_t off = 0;
        while (off < size) {
            ssize_t n = write(fd, data + off, size - off);
            if (n <= 0) break;
            off += static_cast<size_t>(n);
        }
        close(fd);
        ok_ = off == size;
    }
    ~FuzzTempFile() { if (!path_.empty()) unlink(path_.c_str()); }
    bool ok() const { return ok_; }
    const std::string & path() const { return path_; }
private:
    std::string path_;
    bool ok_ = false;
};
