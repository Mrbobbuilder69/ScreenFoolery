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
using command_ptr = void(*)(size_t arg_n, const char** args);
namespace serialcommands{
    //should be designed to take in a full line terminated by a \0 character, arguments are space-seperated
    //Will need to redesign the command input to tokenise the line after it is read in
    struct command{
        const char* call_id;
        const char* description;
        const size_t arg_count;
        command_ptr command;
    };
    extern const command command_list[];//to be defined in the command cpp, not the arduinoutils cpp to maximise portability(oooo fancy words)
    extern const size_t command_count;
    constexpr size_t CHAR_BUF_MAX = 128;
    constexpr size_t MAX_ARGS = 8;
    void ReadSerialCommands();
}

enum class commanderror{
    Ok = 0,
    MaxArgsExceeded,
    InvalidArgs,
    InvalidCommand
};

inline void PrintCommandError(commanderror error){
    switch (error){
        case commanderror::Ok:
            break;
        case commanderror::MaxArgsExceeded:
            Serial.println("ERROR::COMMAND::Maximum argument count exceeded, please try again");
            break;
        case commanderror::InvalidArgs:
            Serial.println("ERROR::COMMAND::Incorrect number of arguments for desired command");
            break;
        case commanderror::InvalidCommand:
            Serial.println("ERROR::COMMAND::Unrecognised command input, try again perchance?");
            break;
    }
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