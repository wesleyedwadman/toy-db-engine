#pragma once
#include <string>

enum class CommandType {Set, Get, Delete, Unknown, Compact, Help, Info};

struct Command {
    CommandType type{CommandType::Unknown};
    std::string key;
    std::string value; 
};

Command parse(const std::string& input);