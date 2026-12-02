#pragma once

#include <string>
#include <vector>

enum class TokenType
{
    Identifier,
    Integer,
    External,
    Str,
    String,
    Comma,

    Def,
    Int,
    Return,
    If,
    Else,
    While,
    Break,
    Continue,

    Arrow,

    Equal,
    EqualEqual,
    NotEqual,
    Greater,
    Less,
    GreaterEqual,
    LessEqual,

    Plus,
    Minus,
    Star,
    Slash,

    LeftParen,
    RightParen,
    Colon,

    Newline,
    Indent,
    Dedent,

    End

};

struct Token
{
    TokenType type;
    std::string value;
    int line;
};

class Lexer
{
public:
    explicit Lexer(const std::string& source);

    std::vector<Token> tokenize();

private:
    std::string source;
};
