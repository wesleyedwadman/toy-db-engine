#include "sql_parse.h"
#include "sql_token.h"
#include "sql_ast.h"
#include <stdexcept>

namespace tSQL {

struct P {
    const std::vector<Token>& t; size_t i=0;
    const Token& peek() const { return t[i]; }
    const Token& get() { return t[i++]; }
    bool accept(TokenKind k){ if (peek().kind==k){ ++i; return true; } return false; }
    void expect(TokenKind k, const char* msg){
        if (!accept(k)) throw std::runtime_error(msg);
    }
};

static ColumnType to_coltype(const Token& tok){
  if(tok.kind==TokenKind::INT_T)  return ColumnType::INT;
  if(tok.kind==TokenKind::TEXT_T) return ColumnType::TEXT;
  throw std::runtime_error("Expected type INT or TEXT");
}

static StmtCreateTable parseCreate(P& p){
    p.expect(TokenKind::CREATE, "Expected CREATE");
    p.expect(TokenKind::TABLE,  "Expected TABLE");
    if (p.peek().kind!=TokenKind::Ident) throw std::runtime_error("Expected table name");
    std::string name = p.get().text;

    p.expect(TokenKind::LeftParen, "Expected '('");
    std::vector<ColumnDefinition> columns;
    while (true) {
        if (p.peek().kind==TokenKind::RightParen){ p.get(); break; }
        if (p.peek().kind!=TokenKind::Ident) throw std::runtime_error("Expected column name");
        std::string cname = p.get().text;
        ColumnType ctype = to_coltype(p.get()); // must be INT/TEXT
        columns.push_back({cname, ctype});
        if (p.peek().kind==TokenKind::Comma){ p.get(); continue; }
        p.expect(TokenKind::RightParen, "Expected ')'");
        break;
    }

    return {name, columns};
}

static StmtInsert parseInsert(P& p){
    p.expect(TokenKind::INSERT, "Expected INSERT");
    p.expect(TokenKind::INTO,   "Expected INTO");
    if (p.peek().kind!=TokenKind::Ident) throw std::runtime_error("Expected table name");
    std::string tname = p.get().text;
    p.expect(TokenKind::VALUES,   "Expected VALUES");
    p.expect(TokenKind::LeftParen,"Expected '('");

    std::vector<std::string> vals;
    while (true) {
        if (p.peek().kind==TokenKind::RightParen){ p.get(); break; }
        if (p.peek().kind==TokenKind::StrLit || p.peek().kind==TokenKind::IntLit) {
            vals.push_back(p.get().text);
        } else {
            throw std::runtime_error("Expected string or integer literal");
        }
        if (p.peek().kind==TokenKind::Comma){ p.get(); continue; }
        p.expect(TokenKind::RightParen, "Expected ')'");
        break;
    }
    
    return {tname, vals};
}

static StmtSelect parseSelect(P& p){
    p.expect(TokenKind::SELECT,"Expected SELECT");

    std::vector<std::string> columns;
    if(p.peek().kind==TokenKind::Star){p.get();}
    else {
        if(p.peek().kind!=TokenKind::Ident) throw std::runtime_error("Expected * or column list");
        columns.push_back(p.get().text);
        while(p.peek().kind==TokenKind::Comma){p.get ();
            if(p.peek().kind!=TokenKind::Ident) throw std::runtime_error("Expected column name");
            columns.push_back(p.get().text);
        }
    }

    p.expect(TokenKind::FROM,"Expected FROM");
    if(p.peek().kind!=TokenKind::Ident) throw std::runtime_error("Expected table name");
    std::string tname=p.get().text;

    StmtSelect S{tname, columns, false, "", "", false};

    if(p.peek().kind==TokenKind::WHERE){
        p.get();
        if(p.peek().kind!=TokenKind::Ident) throw std::runtime_error("Expected column in WHERE");
        S.has_where=true;
        S.where_column = p.get().text;
        p.expect(TokenKind::Eq, "Expected '=' in WHERE");
        if(p.peek().kind==TokenKind::IntLit){
            S.where_value = p.get().text;
            S.where_value_is_int=true;
        } else if(p.peek().kind==TokenKind::StrLit){
            S.where_value = p.get().text;
        } else {
            throw std::runtime_error("Expected literal in WHERE");
        }
    }

    return S;
}

ParseResult parse(const std::string& sqltxt){
    try{
        auto tokens = tokenize(sqltxt);
        P p{tokens,0};
        if(tokens.empty()) return {false, "empty", {}};
        TokenKind k = p.peek().kind;
        if(k==TokenKind::CREATE) return {true, "", Stmt(parseCreate(p))};
        if(k==TokenKind::INSERT) return {true,"", Stmt(parseInsert(p))};
        if(k==TokenKind::SELECT) return {true,"", Stmt(parseSelect(p))};
        return {false,"Unrecognized statement (expect CREATE/INSERT/SELECT)", {}};
    } catch(const std::exception& e){
        return {false,e.what(),{}};
    }
}
}

