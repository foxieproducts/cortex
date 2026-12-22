// SPDX-License-Identifier: MPL-2.0
// Copyright (c) Foxie Products, LLC

#include "fxc/file_access.hpp"

#include <cstdlib>
#include <vector>

namespace {
void Check(bool value) { if (!value) std::abort(); }
struct Memory {
    std::vector<uint8_t> data;
    bool shortRead = false, shortWrite = false, corrupt = false, failSeek = false;
    unsigned opens = 0, closes = 0, flushes = 0;
    struct Handle {
        Memory& fs;
        size_t pos = 0;
        explicit operator bool() const { return true; }
        size_t size() const { return fs.data.size(); }
        bool seek(size_t at, int) { pos = at; return !fs.failSeek; }
        size_t read(uint8_t* dst, size_t n) {
            if (fs.shortRead) --n;
            if (n) std::memcpy(dst, fs.data.data() + pos, n);
            if (n && fs.corrupt) dst[0] ^= 1;
            return n;
        }
        size_t write(const uint8_t* src, size_t n) {
            if (fs.shortWrite) --n;
            fs.data.insert(fs.data.end(), src, src + n);
            return n;
        }
        void flush() { ++fs.flushes; }
        void close() { ++fs.closes; }
    };
    Handle open(const char*, const char* mode) {
        ++opens;
        if (*mode == 'w') data.clear();
        return {*this};
    }
};
}

int main() {
    using namespace fxc::file_access;
    unsigned probes = 0, formats = 0;
    auto mount = [&](bool mounted, bool erased, bool allow, bool initialized) {
        return MountIfSafe(allow, [=] { return mounted; },
                           [&] { ++probes; return erased; },
                           [&] { ++formats; return initialized; });
    };
    auto state = mount(true, true, true, true);
    Check(state.mounted && !state.erased && !probes && !formats);
    state = mount(false, false, true, true);
    Check(!state.mounted && !state.erased && probes == 1 && !formats);
    state = mount(false, true, false, true);
    Check(!state.mounted && state.erased && probes == 2 && !formats);
    state = mount(false, true, true, false);
    Check(!state.mounted && state.erased && formats == 1);
    state = mount(false, true, true, true);
    Check(state.mounted && state.erased && formats == 2);
    uint32_t size = 19;
    Check(Classify(false, 5, size) == Status::IoFailure && !size);
    Check(Classify(true, -1, size) == Status::IoFailure);
    Check(Classify(true, INT64_C(4294967296), size) == Status::IoFailure);
    Check(Classify(true, UINT32_MAX, size) == Status::Present && size == UINT32_MAX);
    unsigned removes = 0;
    Status status = Status::IoFailure;
    auto clear = [&] {
        return RemoveVerified([&] { return status; }, [&] { ++removes; return true; });
    };
    Check(!clear() && !removes);
    status = Status::Missing;
    Check(clear() && !removes);
    status = Status::Present;
    Check(!clear() && removes == 1);
    Check(RemoveVerified([&] { return status; }, [&] {
        status = Status::Missing;
        return true;
    }));
    Memory fs;
    uint8_t scratch[3]{};
    const uint8_t payload[] = {1, 2, 3};
    auto chunk = [&](size_t offset, size_t n) {
        return WriteVerifiedChunk(fs, 0, "sample", offset, payload, n,
                                  6, scratch, sizeof scratch);
    };
    Check(!WriteVerifiedChunk(fs, 0, "sample", 0, scratch, 2, 3, scratch + 1, 2));
    Check(!chunk(0, 4) && !chunk(SIZE_MAX, 3) && !chunk(0, 0) && !fs.opens);
    Check(chunk(0, 3) && !chunk(2, 3) && fs.data.size() == 3);
    Check(chunk(3, 3) && fs.data.size() == 6 && fs.flushes == 2);
    auto input = fs.open("sample", "r");
    Check(ReadAt(input, 0, 6, nullptr, 0));
    Check(!ReadAt(input, 0, 6, scratch, 1) && !ReadAt(input, 0, 1, scratch, SIZE_MAX));
    Check(!ReadAt(input, 0, 0, nullptr, 1));
    input.close();
    for (bool* fault : {&fs.shortRead, &fs.shortWrite, &fs.corrupt, &fs.failSeek}) {
        *fault = true;
        Check(!chunk(0, 3));
        *fault = false;
        Check(fs.opens == fs.closes);
    }
}
