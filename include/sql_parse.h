#pragma once
#include <string>
#include "sql_ast.h"

namespace tSQL {

    struct ParseResult {
        bool ok;
        std::string err;
        Stmt stmt;
    };

    ParseResult parse(const std::string& sql);

}