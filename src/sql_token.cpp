#include "sql_token.h"
#include <cctype>

namespace tSQL {

static bool is_ident0(char c){ return std::isalpha((unsigned char)c) || c=='_'; }
static bool is_ident (char c){ return std::isalnum((unsigned char)c) || c=='_'; }

static TokenKind kw(const std::string& U) {
    if (U=="CREATE") return TokenKind::CREATE;
    if (U=="TABLE")  return TokenKind::TABLE;
    if (U=="INSERT") return TokenKind::INSERT;
    if (U=="INTO")   return TokenKind::INTO;
    if (U=="VALUES") return TokenKind::VALUES;
    if (U=="SELECT") return TokenKind::SELECT;
    if (U=="FROM")   return TokenKind::FROM;
    if (U=="WHERE")  return TokenKind::WHERE;
    if (U=="INT")    return TokenKind::INT_T;
    if (U=="TEXT")   return TokenKind::TEXT_T;
    return TokenKind::Ident;
}

std::vector<Token> tokenize(const std::string& s) {
    std::vector<Token> out;
    int i=0, n=(int)s.size(), line=1, column=1;

    auto push=[&](TokenKind k, std::string t=""){
        out.push_back({k, std::move(t), line, column});
    };

    while (i<n) {
        char c = s[i];

        // whitespace / newlines
        if (c=='\r') { ++i; column=1; continue; }
        if (c=='\n') { ++i; ++line; column=1; continue; }
        if (std::isspace((unsigned char)c)) { ++i; ++column; continue; }

        // single-char tokens
        if (c=='(') { push(TokenKind::LeftParen, "(");  ++i; ++column; continue; }
        if (c==')') { push(TokenKind::RightParen, ")"); ++i; ++column; continue; }
        if (c==',') { push(TokenKind::Comma, ",");      ++i; ++column; continue; }
        if (c=='*') { push(TokenKind::Star, "*");       ++i; ++column; continue; }
        if (c=='=') { push(TokenKind::Eq, "=");         ++i; ++column; continue; }

        if (c=='"') {
            ++i; ++column;
            std::string v;
            bool esc=false;
            while (i<n) {
                char d = s[i++];
                ++column;
                if (esc) { v.push_back(d); esc=false; }
                else if (d=='\\') { esc=true; }
                else if (d=='"') { break; }
                else v.push_back(d);
            }
            push(TokenKind::StrLit, v);
            continue;
        }

        // integer literal
        if (std::isdigit((unsigned char)c)) {
            int j=i;
            while (j<n && std::isdigit((unsigned char)s[j])) ++j;
            push(TokenKind::IntLit, s.substr(i, j-i));
            column += (j-i); i=j; continue;
        }

        // identifier / keyword
        if (is_ident0(c)) {
            int j=i;
            while (j<n && is_ident(s[j])) ++j;
            std::string t = s.substr(i, j-i);
            std::string U = t; for (char& ch : U) ch = (char)std::toupper((unsigned char)ch);
            TokenKind k = kw(U);
            // keep original text for idents; for keywords we can store U (not required)
            push(k, k==TokenKind::Ident ? t : U);
            column += (j-i); i=j; continue;
        }

        // unknown char: skip it
        ++i; ++column;
    }

    out.push_back({TokenKind::End, "", line, column});
    return out;
}

}