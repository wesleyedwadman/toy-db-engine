#include "storage.h"
#include <iostream>
#include <filesystem>

using std::uint8_t;
using std::uint32_t;

static constexpr uint8_t REC_SET = 'S';
static constexpr uint8_t REC_DEL = 'D';

Storage::Storage(const std::string& wal_path, std::size_t auto_compact_bytes)
    : wal_path_(wal_path),
      auto_compact_bytes_(auto_compact_bytes)
{
    loadFromWal();

    wal_.open(wal_path_, std::ios::binary | std::ios::app);
    if (!wal_) {
        std::cerr << "ERROR: Couldn't open WAL for append: " << wal_path_ << "\n";
        std::exit(1);
    }
    wal_.flush();
}

Storage::~Storage() {
    if (wal_.is_open()) wal_.flush();
}

void Storage::execute(const Command& cmd) {
    switch (cmd.type) {
        case CommandType::Set:
            appendSet(cmd.key, cmd.value);      // WAL first
            data_[cmd.key] = cmd.value;         // then memory
            std::cout << "OK\n";
            break;

        case CommandType::Get: {
            auto it = data_.find(cmd.key);
            if (it != data_.end()) std::cout << it->second << "\n";
            else std::cout << "NULL\n";
            break;
        }

        case CommandType::Delete: {
            auto it = data_.find(cmd.key);
            if (it != data_.end()) {
                appendDel(cmd.key);
                data_.erase(it);
                std::cout << "Deleted\n";
            } else {
                std::cout << "Key not found\n";
            }
            break;
        }

        case CommandType::Help:
            printHelp();
            break;

        case CommandType::Info:
            printInfo();
            break;

        case CommandType::Compact:
            compact();
            std::cout << "Compacted\n";
            break;

        default:
            std::cout << "Unknown command\n";
            break;
    }
}

/* ---------- WAL helpers + auto-compact ---------- */

void Storage::appendSet(const std::string& key, const std::string& value) {
    writeU8(wal_, REC_SET);
    writeU32(wal_, static_cast<uint32_t>(key.size()));
    writeU32(wal_, static_cast<uint32_t>(value.size()));
    wal_.write(key.data(), static_cast<std::streamsize>(key.size()));
    wal_.write(value.data(), static_cast<std::streamsize>(value.size()));
    wal_.flush();
    maybeAutoCompact();
}

void Storage::appendDel(const std::string& key) {
    writeU8(wal_, REC_DEL);
    writeU32(wal_, static_cast<uint32_t>(key.size()));
    writeU32(wal_, 0);
    wal_.write(key.data(), static_cast<std::streamsize>(key.size()));
    wal_.flush();
    maybeAutoCompact();
}

void Storage::loadFromWal() {
    std::ifstream in(wal_path_, std::ios::binary);
    if (!in) return;

    uint8_t tag;
    while (readU8(in, tag)) {
        uint32_t klen = 0, vlen = 0;
        if (!readU32(in, klen)) break;
        if (!readU32(in, vlen)) break;

        std::string key, val;
        key.resize(klen);
        if (!in.read(key.data(), klen)) break;

        if (tag == REC_SET) {
            val.resize(vlen);
            if (!in.read(val.data(), vlen)) break;
            data_[key] = val;
        } else if (tag == REC_DEL) {
            data_.erase(key);
        } else {
            break; // unknown tag
        }
    }
}

void Storage::compact() {
    const std::string tmp = wal_path_ + ".tmp";

    std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
    if (!out) {
        std::cerr << "ERROR: Could not open temp for compaction\n";
        return;
    }

    for (const auto& [k, v] : data_) {
        writeU8(out, REC_SET);
        writeU32(out, static_cast<uint32_t>(k.size()));
        writeU32(out, static_cast<uint32_t>(v.size()));
        out.write(k.data(), static_cast<std::streamsize>(k.size()));
        out.write(v.data(), static_cast<std::streamsize>(v.size()));
    }
    out.flush();
    out.close();

    if (wal_.is_open()) wal_.close();
    std::filesystem::rename(tmp, wal_path_);
    wal_.open(wal_path_, std::ios::binary | std::ios::app);
    wal_.flush();
}

void Storage::maybeAutoCompact() {
    if (auto_compact_bytes_ == 0) return; // disabled
    std::error_code ec;
    auto sz = std::filesystem::file_size(wal_path_, ec);
    if (!ec && sz >= auto_compact_bytes_) {
        compact();
        std::cout << "(auto-compact)\n";
    }
}

/* ---------- Info / Helpers ---------- */

std::size_t Storage::count() const {
    return data_.size();
}

std::size_t Storage::walSize() const {
    std::error_code ec;
    auto sz = std::filesystem::file_size(wal_path_, ec);
    return ec ? 0u : static_cast<std::size_t>(sz);
}

void Storage::printHelp() const {
    std::cout
      << "Commands:\n"
      << "  SET <key> <value>         (value may be quoted, supports \\\" and \\\\\\ )\n"
      << "  GET <key>\n"
      << "  DELETE <key>\n"
      << "  INFO                       (keys count, WAL size)\n"
      << "  COMPACT                    (manual compaction)\n"
      << "  HELP\n"
      << "  EXIT\n";
}

void Storage::printInfo() const {
    std::cout << "keys=" << count() << " wal_bytes=" << walSize() << "\n";
}

/* ---------- low-level IO ---------- */

void Storage::writeU8(std::ostream& os, std::uint8_t v)   {os.write(reinterpret_cast<const char*>(&v), 1);}
void Storage::writeU32(std::ostream& os, std::uint32_t v) {os.write(reinterpret_cast<const char*>(&v), 4);}

bool Storage::readU8(std::istream& is, std::uint8_t& v)   {return static_cast<bool>(is.read(reinterpret_cast<char*>(&v), 1));}
bool Storage::readU32(std::istream& is, std::uint32_t& v) {return static_cast<bool>(is.read(reinterpret_cast<char*>(&v), 4));}

bool Storage::get(const std::string& key, std::string& out) const {
    auto it = data_.find(key);
    if (it == data_.end()) return false;
    out = it->second;
    return true;
}

void Storage::set(const std::string& key, const std::string& value) {
    appendSet(key, value);
    data_[key] = value;
    maybeAutoCompact();
}

bool Storage::erase(const std::string& key) {
    auto it = data_.find(key);
    if (it == data_.end()) return false;
    appendDel(key);
    data_.erase(it);
    maybeAutoCompact();
    return true;
}