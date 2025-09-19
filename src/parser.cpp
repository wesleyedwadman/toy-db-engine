#include "parser.h"
#include <sstream>
#include <cctype>

static inline void ltrim(std::string& n) {
    size_t i = 0; while (i < n.size() && std::isspace(static_cast<unsigned char>(n[i]))) ++i; n.erase(0, i);
}
static inline void rtrim(std::string& n) {
    if (n.empty()) return;
    size_t i = n.size(); while (i && std::isspace(static_cast<unsigned char>(n[i-1]))) --i; n.erase(i);
}
static inline void trim(std::string& n) { ltrim(n); rtrim(n); }

static bool read_token(std::istringstream& iss, std::string& out) {
    return static_cast<bool>(iss >> out);
}


static bool read_value(std::istringstream& iss, std::string& out) {
    while (iss && std::isspace(iss.peek())) iss.get();

    if (!iss) return false;

    if (iss.peek() == '"') {
        // Quoted string
        iss.get(); // consume opening "
        std::string v; v.reserve(32);
        bool escaped = false;
        int ch;
        while ((ch = iss.get()) != EOF) {
            if (escaped) {
                if (ch == '"' || ch == '\\') v.push_back(static_cast<char>(ch));
                else { v.push_back('\\'); v.push_back(static_cast<char>(ch)); }
                escaped = false;
            } else {
                if (ch == '\\') escaped = true;
                else if (ch == '"') break; // end quote
                else v.push_back(static_cast<char>(ch));
            }
        }
        out = std::move(v);
        return true;
    } else {

        return static_cast<bool>(iss >> out);
    }
}

Command parse(const std::string& input) {
    std::string line = input;
    trim(line);
    if (line.empty()) return {CommandType::Unknown, "", ""};

    std::istringstream iss(line);
    std::string cmd;
    if (!read_token(iss, cmd)) return {CommandType::Unknown, "", ""};

    for (auto& c : cmd) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));

    if (cmd == "SET") {
        std::string key, value;
        if (!read_token(iss, key)) return {CommandType::Unknown, "", ""};
        if (!read_value(iss, value)) return {CommandType::Unknown, "", ""};
        return {CommandType::Set, key, value};
    } else if (cmd == "GET") {
        std::string key;
        if (!read_token(iss, key)) return {CommandType::Unknown, "", ""};
        return {CommandType::Get, key, ""};
    } else if (cmd == "DELETE") {
        std::string key;
        if (!read_token(iss, key)) return {CommandType::Unknown, "", ""};
        return {CommandType::Delete, key, ""};
    } else if (cmd == "HELP") {
        return {CommandType::Help, "", ""};
    } else if (cmd == "INFO") {
        return {CommandType::Info, "", ""};
    } else if (cmd == "COMPACT") {
        return {CommandType::Compact, "", ""};
    }

    return {CommandType::Unknown, "", ""};
}