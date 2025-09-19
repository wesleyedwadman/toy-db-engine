#include "heap.h"
#include <fstream>
#include <vector>
#include <cstring>
#include <filesystem>
#include <stdexcept>

#pragma pack(push, 1)
struct Slot {uint16_t off {0xFFFF}; uint16_t len{0};};
struct PageHeader {
    uint16_t slot_count{0};
    uint16_t free_start{sizeof(PageHeader)};
    uint16_t free_end{0};
    uint16_t reserved{0};
};

#pragma pack(pop)

static constexpr uint16_t TOMBSTONE = 0xFFFF;

static void ensureSize(std::fstream& f, uint64_t size) {
    f.seekp(0, std::ios::end);
    auto current = static_cast<uint64_t>(f.tellp());
    if (current < size) {
        std::vector<char> zeros(size -current, 0);
        f.write(zeros.data(), zeros.size());
        f.flush();
    }
}

static std::fstream openRW(const std::string& path) {
    std::fstream f(path, std::ios::in | std::ios::out | std::ios::binary);
    if (!f.is_open()) {
        // create
        std::fstream c(path, std::ios::out | std::ios::binary);
        c.close();
        f.open(path, std::ios::in | std::ios::out | std::ios::binary);
    }
    if (!f) throw std::runtime_error("HeapFile: open failed: " + path);
    return f;
}

HeapFile::HeapFile(const std::string& path, uint32_t page_size)
    : path_(path), page_size_(page_size), fd_(-1), num_pages_(0) {
    loadOrCreate();
}

bool HeapFile::loadOrCreate() {
        std::fstream f = openRW(path_);
    f.seekg(0, std::ios::end);
    auto size = static_cast<uint64_t>(f.tellg());
    if (size == 0) {
        // write first empty page
        std::vector<char> buf(page_size_, 0);
        auto* hdr = reinterpret_cast<PageHeader*>(buf.data());
        hdr->free_start = sizeof(PageHeader);
        hdr->free_end   = static_cast<uint16_t>(page_size_);
        hdr->slot_count = 0;
        ensureSize(f, page_size_);
        f.seekp(0, std::ios::beg);
        f.write(buf.data(), buf.size());
        f.flush();
        num_pages_ = 1;
    } else {
        num_pages_ = static_cast<uint32_t>((size + page_size_ - 1) / page_size_);
    }
    return true;
}

void HeapFile::ensureOpen() const {}

void HeapFile::readPage(uint32_t pno, std::vector<char>& buf) const {
    std::fstream f = openRW(path_);
    buf.resize(page_size_);
    f.seekg(static_cast<std::streamoff>(uint64_t(pno) * page_size_), std::ios::beg);
    f.read(buf.data(), buf.size());
}

void HeapFile::writePage(uint32_t pno, const std::vector<char>& buf) {
    std::fstream f = openRW(path_);
    ensureSize(f, (uint64_t(pno) + 1) * page_size_);
    f.seekp(static_cast<std::streamoff>(uint64_t(pno) * page_size_), std::ios::beg);
    f.write(buf.data(), buf.size());
    f.flush();
}

uint32_t HeapFile::appendEmptyPage() {
    std::vector<char> buf(page_size_, 0);
    auto* header = reinterpret_cast<PageHeader*>(buf.data());
    header->free_start = sizeof(PageHeader);
    header->free_end   = static_cast<uint16_t>(page_size_);
    header->slot_count = 0;
    uint32_t pno = num_pages_++;
    writePage(pno, buf);
    return pno;
}

uint16_t HeapFile::tryInsertIntoPage(uint32_t pno, std::string_view bytes) {
    std::vector<char> buf; readPage(pno, buf);
    auto* header = reinterpret_cast<PageHeader*>(buf.data());

    // Reuse tombstoned slots if any and enough contiguous space
    // Required space = 1 slot (2x16) if adding new slot + payload
    const uint16_t payload = static_cast<uint16_t>(bytes.size());
    const bool needNewSlot = true; // (MVP: always append slot)
    uint16_t slot_bytes = needNewSlot ? sizeof(Slot) : 0;

    if (header->free_end < header->free_start + slot_bytes + payload) return TOMBSTONE;

    // place payload at end
    header->free_end = static_cast<uint16_t>(header->free_end - payload);
    std::memcpy(buf.data() + header->free_end, bytes.data(), payload);

    // add slot at top
    Slot s; s.off = header->free_end; s.len = payload;
    char* slot_base = buf.data() + sizeof(PageHeader);
    std::memcpy(slot_base + header->slot_count * sizeof(Slot), &s, sizeof(Slot));
    header->slot_count++;

    writePage(pno, buf);
    return static_cast<uint16_t>(header->slot_count - 1);
}

RID HeapFile::insert(std::string_view bytes) {
    // try last page, else new page
    if (num_pages_ == 0) appendEmptyPage();
    uint32_t p = num_pages_ - 1;
    uint16_t s = tryInsertIntoPage(p, bytes);
    if (s == TOMBSTONE) {
        p = appendEmptyPage();
        s = tryInsertIntoPage(p, bytes);
        if (s == TOMBSTONE) throw std::runtime_error("insert failed: too large record");
    }
    return RID{p, s};
}

bool HeapFile::read(const RID& rid, std::vector<char>& out) const {
    if (rid.page_no >= num_pages_) return false;
    std::vector<char> buf; readPage(rid.page_no, buf);
    auto* hdr = reinterpret_cast<const PageHeader*>(buf.data());
    if (rid.slot_no >= hdr->slot_count) return false;

    const char* slot_base = buf.data() + sizeof(PageHeader);
    Slot s{};
    std::memcpy(&s, slot_base + rid.slot_no * sizeof(Slot), sizeof(Slot));
    if (s.off == TOMBSTONE || s.len == 0) return false;

    out.resize(s.len);
    std::memcpy(out.data(), buf.data() + s.off, s.len);
    return true;
}

HeapFile::~HeapFile() {}

void HeapFile::put16(char* p, uint16_t v){std::memcpy(p,&v,2);}
void HeapFile::put32(char* p, uint32_t v){std::memcpy(p,&v,4);}
uint16_t HeapFile::get16(const char* p){uint16_t v; std::memcpy(&v,p,2); return v;}
uint32_t HeapFile::get32(const char* p){uint32_t v; std::memcpy(&v,p,4); return v;}