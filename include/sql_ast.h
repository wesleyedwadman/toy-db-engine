#pragma once
#include <string>
#include <vector>
#include <variant>

namespace tSQL {

enum class ColumnType {INT, TEXT};

struct ColumnDefinition {std::string name; ColumnType type;};

struct StmtCreateTable {
    std::string name;
    std::vector<ColumnDefinition> columns;
};

struct StmtInsert {
    std::string table;
    std::vector<std::string> values;
};

struct StmtSelect {
    std::string table;
    std::vector<std::string> columns;
    bool has_where=false;
    std::string where_column;
    std::string where_value;
    bool where_value_is_int=false;
};

using Stmt = std::variant<StmtCreateTable, StmtInsert, StmtSelect>;

}