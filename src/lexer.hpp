#pragma once

#include <string>
#include <vector>

enum class TokenType
{
    Identifier,
    Integer,
    Character,
    External,
    Str,
    String,
    Comma,

    Def,
    Import,
    Typedef,
    Struct,
    Class,
    Namespace,
    Int,
    Unsigned,
    Char,
    Return,
    If,
    Else,
    While,
    Break,
    Continue,
    Asm,
    AssemblyText,
    C11Text,
    C11,
    Pass,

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
    Increment,
    Decrement,
    Star,
    Slash,
    Percent,
    Power,
    Ampersand,

    LeftParen,
    RightParen,
    LeftBracket,
    RightBracket,
    Colon,
    Dot,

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
