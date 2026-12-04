#include "lexer.hpp"

#include <cctype>
#include <stdexcept>
#include <vector>
#include <stdexcept>

Lexer::Lexer(const std::string& source)
    : source(source)
{
}

std::vector<Token> Lexer::tokenize()
{
    std::vector<Token> tokens;
    std::vector<int> indentation = {0};

    size_t i = 0;
    int line = 1;
    bool line_start = true;
    bool assembly_header = false;
    bool assembly_block_pending = false;
    bool c_header = false;
    bool c_block_pending = false;

    while (i < source.size())
    {
        if (line_start && c_block_pending)
        {
            c_block_pending = false;
            const int c_line = line;
            int c_indent = 0;
            bool captured = false;
            std::string c;

            while (i < source.size())
            {
                const size_t line_start_index = i;
                int spaces = 0;
                while (i < source.size() &&
                       (source[i] == ' ' || source[i] == '\t'))
                {
                    spaces += source[i] == '\t' ? 4 : 1;
                    ++i;
                }

                const size_t content_start = i;
                size_t line_end = i;
                while (line_end < source.size() &&
                       source[line_end] != '\n')
                    ++line_end;

                const size_t content_end =
                    (line_end > content_start &&
                     source[line_end - 1] == '\r')
                        ? line_end - 1
                        : line_end;
                const bool blank = content_start == content_end;

                if (!blank && !captured)
                {
                    if (spaces <= indentation.back())
                        throw std::runtime_error(
                            "C block must be indented at line " +
                            std::to_string(line)
                        );

                    c_indent = spaces;
                    captured = true;
                    tokens.push_back({TokenType::Indent, "", line});
                }
                else if (!blank && spaces < c_indent)
                {
                    i = line_start_index;
                    break;
                }

                if (captured)
                {
                    if (blank)
                    {
                        c += '\n';
                    }
                    else
                    {
                        size_t c_start = line_start_index;
                        int removed_spaces = 0;
                        while (c_start < content_start &&
                               removed_spaces < c_indent)
                        {
                            removed_spaces +=
                                source[c_start] == '\t' ? 4 : 1;
                            ++c_start;
                        }

                        c.append(source, c_start, content_end - c_start);
                        c += '\n';
                    }
                }

                i = line_end;
                if (i < source.size())
                {
                    ++i;
                    ++line;
                }
            }

            if (!captured)
                throw std::runtime_error(
                    "C block must contain an indented line at line " +
                    std::to_string(c_line)
                );

            tokens.push_back({TokenType::C11Text, std::move(c), c_line});
            tokens.push_back({TokenType::Dedent, "", line});
            line_start = true;
            continue;
        }

        if (line_start && assembly_block_pending)
        {
            assembly_block_pending = false;
            const int assembly_line = line;
            int assembly_indent = 0;
            bool captured = false;
            std::string assembly;

            while (i < source.size())
            {
                const size_t line_start_index = i;
                int spaces = 0;
                while (i < source.size() &&
                       (source[i] == ' ' || source[i] == '\t'))
                {
                    spaces += source[i] == '\t' ? 4 : 1;
                    ++i;
                }

                const size_t content_start = i;
                size_t line_end = i;
                while (line_end < source.size() &&
                       source[line_end] != '\n')
                    ++line_end;
                size_t content_end = line_end;
                if (content_end > content_start &&
                    source[content_end - 1] == '\r')
                    --content_end;
                const bool blank = content_start == content_end;

                if (!blank && !captured)
                {
                    if (spaces <= indentation.back())
                        throw std::runtime_error(
                            "Assembly block must be indented at line " +
                            std::to_string(line)
                        );

                    assembly_indent = spaces;
                    captured = true;
                    tokens.push_back({TokenType::Indent, "", line});
                }
                else if (!blank && spaces < assembly_indent)
                {
                    i = line_start_index;
                    break;
                }

                if (captured)
                {
                    if (blank)
                    {
                        assembly += '\n';
                    }
                    else
                    {
                        size_t assembly_start = line_start_index;
                        int removed_spaces = 0;
                        while (assembly_start < content_start &&
                               removed_spaces < assembly_indent)
                        {
                            removed_spaces +=
                                source[assembly_start] == '\t' ? 4 : 1;
                            ++assembly_start;
                        }

                        assembly.append(
                            source,
                            assembly_start,
                            content_end - assembly_start
                        );
                        assembly += '\n';
                    }
                }

                i = line_end;
                if (i < source.size())
                {
                    ++i;
                    ++line;
                }
            }

            if (!captured)
                throw std::runtime_error(
                    "Assembly block must contain an indented line at line " +
                    std::to_string(assembly_line)
                );

            tokens.push_back({
                TokenType::AssemblyText,
                std::move(assembly),
                assembly_line
            });
            tokens.push_back({TokenType::Dedent, "", line});
            line_start = true;
            continue;
        }

        if (line_start)
        {
            int spaces = 0;

            while (i < source.size() &&
                   (source[i] == ' ' || source[i] == '\t'))
            {
                spaces += source[i] == '\t' ? 4 : 1;
                ++i;
            }

            if (i >= source.size())
                break;

            if (source[i] == '\n')
            {
                tokens.push_back({TokenType::Newline, "\\n", line});
                ++i;
                ++line;
                continue;
            }

            if (source[i] == '#')
            {
                while (i < source.size() && source[i] != '\n')
                    ++i;

                continue;
            }

            if (spaces > indentation.back())
            {
                indentation.push_back(spaces);
                tokens.push_back({TokenType::Indent, "", line});
            }
            else
            {
                while (spaces < indentation.back())
                {
                    indentation.pop_back();
                    tokens.push_back({TokenType::Dedent, "", line});
                }

                if (spaces != indentation.back())
                    throw std::runtime_error(
                        "Invalid indentation at line " +
                        std::to_string(line)
                    );
            }

            line_start = false;
        }

        char c = source[i];

        if (c == ' ' || c == '\t' || c == '\r')
        {
            ++i;
            continue;
        }

        if (c == '\n')
        {
            tokens.push_back({TokenType::Newline, "\\n", line});
            if (assembly_header)
            {
                assembly_block_pending = true;
                assembly_header = false;
            }
            if (c_header)
            {
                c_block_pending = true;
                c_header = false;
            }
            ++line;
            ++i;
            line_start = true;
            continue;
        }

        if (c == '#')
        {
            while (i < source.size() && source[i] != '\n')
                ++i;

            continue;
        }

        if (c == '"')
        {
            std::string value;
            ++i;

            while (i < source.size() && source[i] != '"')
            {
                if (source[i] == '\\' && i + 1 < source.size())
                {
                    ++i;

                    if (source[i] == 'n')
                        value += '\n';
                    else if (source[i] == 't')
                        value += '\t';
                    else
                        value += source[i];
                }
                else
                {
                    value += source[i];
                }

                ++i;
            }

            if (i >= source.size())
                throw std::runtime_error(
                    "Unterminated string literal"
                );

            ++i;

            tokens.push_back({
                TokenType::String,
                value,
                line
            });

            continue;
        }

        if (c == '\'')
        {
            ++i;
            if (i >= source.size() || source[i] == '\n')
                throw std::runtime_error("Unterminated character literal");

            char value = source[i++];
            if (value == '\\')
            {
                if (i >= source.size())
                    throw std::runtime_error("Unterminated character literal");

                const char escaped = source[i++];
                if (escaped == 'n')
                    value = '\n';
                else if (escaped == 't')
                    value = '\t';
                else if (escaped == '0')
                    value = '\0';
                else
                    value = escaped;
            }

            if (i >= source.size() || source[i] != '\'')
                throw std::runtime_error(
                    "Character literal must contain exactly one character"
                );

            ++i;
            tokens.push_back({
                TokenType::Character,
                std::to_string(static_cast<unsigned char>(value)),
                line
            });
            continue;
        }
        

        if (std::isdigit(static_cast<unsigned char>(c)))
        {
            size_t start = i;

            while (i < source.size() &&
                   std::isdigit(static_cast<unsigned char>(source[i])))
                ++i;

            tokens.push_back({
                TokenType::Integer,
                source.substr(start, i - start),
                line
            });

            continue;
        }

        if (std::isalpha(static_cast<unsigned char>(c)) || c == '_')
        {
            size_t start = i;

            while (i < source.size())
            {
                char ch = source[i];

                if (!std::isalnum(static_cast<unsigned char>(ch)) &&
                    ch != '_')
                    break;

                ++i;
            }


            std::string word = source.substr(start, i - start);
            TokenType type = TokenType::Identifier;

            if (word == "def")
                type = TokenType::Def;
            else if (word == "import")
                type = TokenType::Import;
            else if (word == "typedef")
                type = TokenType::Typedef;
            else if (word == "struct")
                type = TokenType::Struct;
            else if (word == "class")
                type = TokenType::Class;
            else if (word == "namespace")
                type = TokenType::Namespace;
            else if (word == "pass")
                type = TokenType::Pass;
            else if (word == "int")
                type = TokenType::Int;
            else if (word == "char")
                type = TokenType::Char;
            else if (word == "return")
                type = TokenType::Return;
            else if (word == "if")
                type = TokenType::If;
            else if (word == "else")
                type = TokenType::Else;
            else if (word == "External")
                type = TokenType::External;
            else if (word == "str")
                type = TokenType::Str;
            else if (word == "while")
                type = TokenType::While;
            else if (word == "break")
                type = TokenType::Break;
            else if (word == "continue")
                type = TokenType::Continue;
            else if (word == "c11")
            {
                type = TokenType::C11;

                size_t lookahead = i;
                while (lookahead < source.size() &&
                       (source[lookahead] == ' ' ||
                        source[lookahead] == '\t' ||
                        source[lookahead] == '\r'))
                    ++lookahead;
                c_header =
                    lookahead < source.size() && source[lookahead] == ':';
            }
            else if (word == "asm")
            {
                type = TokenType::Asm;

                size_t lookahead = i;
                while (lookahead < source.size() &&
                       (source[lookahead] == ' ' ||
                        source[lookahead] == '\t' ||
                        source[lookahead] == '\r'))
                    ++lookahead;
                assembly_header =
                    lookahead < source.size() && source[lookahead] == ':';
            }

            tokens.push_back({type, word, line});
            continue;

        }

        

        auto add = [&](TokenType type, size_t count)
        {
            tokens.push_back({
                type,
                source.substr(i, count),
                line
            });

            i += count;
        };

        if (source.compare(i, 2, "->") == 0)
            add(TokenType::Arrow, 2);
        else if (source.compare(i, 2, "++") == 0)
            add(TokenType::Increment, 2);
        else if (source.compare(i, 2, "--") == 0)
            add(TokenType::Decrement, 2);
        else if (source.compare(i, 2, "==") == 0)
            add(TokenType::EqualEqual, 2);
        else if (source.compare(i, 2, "!=") == 0)
            add(TokenType::NotEqual, 2);
        else if (source.compare(i, 2, ">=") == 0)
            add(TokenType::GreaterEqual, 2);
        else if (source.compare(i, 2, "<=") == 0)
            add(TokenType::LessEqual, 2);
        else if (source.compare(i, 2, "**") == 0)
            add(TokenType::Power, 2);
        else
        {
            switch (c)
            {
                case '=': add(TokenType::Equal, 1); break;
                case '>': add(TokenType::Greater, 1); break;
                case '<': add(TokenType::Less, 1); break;
                case '+': add(TokenType::Plus, 1); break;
                case '-': add(TokenType::Minus, 1); break;
                case '*': add(TokenType::Star, 1); break;
                case '/': add(TokenType::Slash, 1); break;
                case '%': add(TokenType::Percent, 1); break;
                case '&': add(TokenType::Ampersand, 1); break;
                case '(': add(TokenType::LeftParen, 1); break;
                case ')': add(TokenType::RightParen, 1); break;
                case '[': add(TokenType::LeftBracket, 1); break;
                case ']': add(TokenType::RightBracket, 1); break;
                case ':': add(TokenType::Colon, 1); break;
                case '.': add(TokenType::Dot, 1); break;
                case ',': add(TokenType::Comma, 1); break;

                default:
                    throw std::runtime_error(
                        "Unexpected character at line " +
                        std::to_string(line)
                    );
            }
        }
    }

    while (indentation.size() > 1)
    {
        indentation.pop_back();
        tokens.push_back({TokenType::Dedent, "", line});
    }

    tokens.push_back({TokenType::End, "", line});

    return tokens;
}
