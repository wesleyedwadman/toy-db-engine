#include <iostream>
#include <string>
#include <cctype>
#include "parser.h"
#include "storage.h"
#include "exec.h"

static std::string upper_prefix(const std::string& s, size_t n){
    std::string a; a.reserve(n);
    for(size_t i=0;i<n && i<s.size();++i) a.push_back((char)std::toupper((unsigned char)s[i]));
    return a;
}

int main() {
    Storage db{"customdb.wal"}; 
    std::string line;

    std::cout << "Welcome to CustomDB (C++). Type HELP for commands; EXIT to quit.\n";

    while (true) {
        std::cout << "> ";
        if (!std::getline(std::cin, line)) break;
        if (line == "EXIT") break;

        std::string up4 = upper_prefix(line, 6);
        if (up4.rfind("CREATE",0)==0 || up4.rfind("INSERT",0) == 0 || up4.rfind("SELECT", 0) == 0) {
            tSQL::execute(db, line);
            continue;
        }

        Command cmd = parse(line);
        db.execute(cmd);
    }
    return 0;
}