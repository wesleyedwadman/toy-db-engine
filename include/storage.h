#pragma once
#include <string>
#include <unordered_map>
#include "parser.h"
#include <fstream>
#include <vector>
#include <cstdint>
#include <cstddef>

class Storage {
public:
    explicit Storage(const std::string& wal_path = "customdb.wal",
                     std::size_t auto_compact_bytes = 2 * 1024 * 1024); // default 2MB
    ~Storage();

    void execute(const Command& cmd);

    void compact();                 

    std::size_t count() const;      
    std::size_t walSize() const;    
    void printHelp() const;       
    void printInfo() const;         

    bool get(const std::string& key, std::string& out) const;
    void set(const std::string&key, const std::string& value);
    bool erase(const std::string& key);

private:
    std::unordered_map<std::string, std::string> data_;
    std::string wal_path_;
    std::ofstream wal_;
    std::size_t auto_compact_bytes_;

    void appendSet(const std::string& key, const std::string& value);
    void appendDel(const std::string& key);
    void loadFromWal();
    void maybeAutoCompact();

    
    static void writeU8 (std::ostream& os, std::uint8_t v);
    static void writeU32(std::ostream& os, std::uint32_t v);
    static bool readU8 (std::istream& is, std::uint8_t& v);
    static bool readU32(std::istream& is, std::uint32_t& v);
};
