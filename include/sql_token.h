#pragma once
#include <string>
#include <vector>

namespace tSQL {

enum class TokenKind {
    End, Ident, IntLit, StrLit, LeftParen, RightParen, Comma, Star, Eq, 
    CREATE, TABLE, INSERT, INTO, VALUES, SELECT, FROM, WHERE, INT_T, TEXT_T
};

struct Token {
    TokenKind kind;
    std::string text;
    int line=1, col=1;
};

std::vector<Token> tokenize(const std::string& sql);

}