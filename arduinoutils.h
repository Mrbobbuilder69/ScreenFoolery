#pragma once
#include <Arduino.h>
/*
#######///////#######
#######///////#######
#######///////#######
#######///////#######
#######///////#######
Italia!!!
*/
using command_ptr = void(*)(const char* args);
namespace serialcommands{
    struct command{
        const char* call_id;
        const char* description;
        const unsigned int argCount;
        command_ptr command;
    };
    extern const command command_list[];//to be defined in the command cpp, not the arduinoutils cpp to maximise portability(oooo fancy words)
    constexpr size_t CHAR_BUF_MAX = 128;
    void ReadSerialCommands();
}

//Really not arsed to implement this myself, claude copied the string view from c++17
struct str_view {
    const char* ptr;
    size_t      len;

    constexpr str_view() : ptr(nullptr), len(0) {}
    constexpr str_view(const char* p, size_t n) : ptr(p), len(n) {}
    str_view(const char* s) : ptr(s), len(strlen(s)) {}       // from a C string

    constexpr char   operator[](size_t i) const { return ptr[i]; }
    constexpr size_t size() const { return len; }
    constexpr str_view substr(size_t pos, size_t n) const {   // no bounds check, keep pos <= len
        return str_view(ptr + pos, (n > len - pos) ? len - pos : n);
    }
    bool operator==(str_view o) const {
        return len == o.len && memcmp(ptr, o.ptr, len) == 0;
    }
};