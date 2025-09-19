#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include <span>

struct RID {
    uint32_t page_no{0};
    uint16_t slot_no{0};
};

class HeapFile {
public:
    explicit HeapFile(const std::string& path, uint32_t page_size = 4096);
    ~HeapFile();

    RID insert(std::string_view bytes);

    bool read(const RID& rid, std::vector<char>& out) const;

    uint32_t pages() const {return num_pages_;}

private:
    std::string path_;
    uint32_t page_size_;
    int fd_;                 
    uint32_t num_pages_;

    bool loadOrCreate();
    void ensureOpen() const;


    void readPage(uint32_t pno, std::vector<char>& buf) const;
    void writePage(uint32_t pno, const std::vector<char>& buf);

    uint16_t tryInsertIntoPage(uint32_t pno, std::string_view bytes);
 
    uint32_t appendEmptyPage();

    
    static void put16(char* p, uint16_t v);
    static void put32(char* p, uint32_t v);
    static uint16_t get16(const char* p);
    static uint32_t get32(const char* p);
};

