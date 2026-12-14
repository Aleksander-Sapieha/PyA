#include "lexer.hpp"

#include <cctype>
#include <unordered_map>
#include <unordered_set>
#include <stdexcept>
#include <vector>
#include <utility>

namespace
{
    struct Macro
    {
        std::vector<std::string> parameters;
        std::string replacement;
        bool function_like = false;
    };

    using MacroMap = std::unordered_map<std::string, Macro>;

    bool is_identifier_start(char c)
    {
        return std::isalpha(static_cast<unsigned char>(c)) || c == '_';
    }

    bool is_identifier_part(char c)
    {
        return std::isalnum(static_cast<unsigned char>(c)) || c == '_';
    }

    std::string trim(const std::string& text)
    {
        size_t start = 0;
        while (start < text.size() &&
               std::isspace(static_cast<unsigned char>(text[start])))
            ++start;

        size_t end = text.size();
        while (end > start &&
               std::isspace(static_cast<unsigned char>(text[end - 1])))
            --end;

        return text.substr(start, end - start);
    }

    bool split_macro_arguments(
        const std::string& text,
        size_t open,
        std::vector<std::string>& arguments,
        size_t& close
    )
    {
        arguments.clear();
        close = text.size();

        int parens = 1;
        int brackets = 0;
        char quote = 0;
        size_t argument_start = open + 1;

        for (size_t i = open + 1; i < text.size(); ++i)
        {
            char c = text[i];

            if (quote)
            {
                if (c == '\\' && i + 1 < text.size())
                    ++i;
                else if (c == quote)
                    quote = 0;
                continue;
            }

            if (c == '"' || c == '\'')
            {
                quote = c;
                continue;
            }
            if (c == '(')
                ++parens;
            else if (c == ')')
            {
                --parens;
                if (parens == 0)
                {
                    if (brackets != 0)
                        return false;
                    arguments.push_back(
                        trim(text.substr(argument_start, i - argument_start))
                    );
                    close = i;
                    return true;
                }
            }
            else if (c == '[')
                ++brackets;
            else if (c == ']')
                --brackets;
            else if (c == ',' && parens == 1 && brackets == 0)
            {
                arguments.push_back(
                    trim(text.substr(argument_start, i - argument_start))
                );
                argument_start = i + 1;
            }
        }

        return false;
    }

    std::string expand_macros(
        const std::string& text,
        const MacroMap& macros,
        std::unordered_set<std::string>& active,
        size_t depth
    );

    std::string substitute_parameters(
        const std::string& replacement,
        const std::vector<std::string>& parameters,
        const std::vector<std::string>& arguments,
        const MacroMap& macros,
        std::unordered_set<std::string>& active,
        size_t depth
    )
    {
        std::string result;

        for (size_t i = 0; i < replacement.size();)
        {
            char c = replacement[i];
            if (c == '"' || c == '\'')
            {
                char quote = c;
                size_t start = i++;
                while (i < replacement.size())
                {
                    if (replacement[i] == '\\' && i + 1 < replacement.size())
                    {
                        i += 2;
                    }
                    else
                    {
                        if (replacement[i++] == quote)
                            break;
                    }
                }
                result.append(replacement, start, i - start);
                continue;
            }

            if (is_identifier_start(c))
            {
                size_t start = i++;
                while (i < replacement.size() &&
                       is_identifier_part(replacement[i]))
                    ++i;

                const std::string name =
                    replacement.substr(start, i - start);
                bool substituted = false;
                for (size_t parameter = 0;
                     parameter < parameters.size();
                     ++parameter)
                {
                    if (name == parameters[parameter])
                    {
                        if (parameter < arguments.size())
                        {
                            result += expand_macros(
                                arguments[parameter],
                                macros,
                                active,
                                depth + 1
                            );
                        }
                        substituted = true;
                        break;
                    }
                }

                if (!substituted)
                    result += name;
                continue;
            }

            result += c;
            ++i;
        }

        return result;
    }

    std::string expand_macros(
        const std::string& text,
        const MacroMap& macros,
        std::unordered_set<std::string>& active,
        size_t depth
    )
    {
        if (depth > 64)
            throw std::runtime_error("Macro expansion is too deeply nested");

        std::string result;

        for (size_t i = 0; i < text.size();)
        {
            char c = text[i];

            if (c == '"' || c == '\'')
            {
                char quote = c;
                size_t start = i++;
                while (i < text.size())
                {
                    if (text[i] == '\\' && i + 1 < text.size())
                    {
                        i += 2;
                    }
                    else
                    {
                        if (text[i++] == quote)
                            break;
                    }
                }
                result.append(text, start, i - start);
                continue;
            }

            if (c == '#')
            {
                size_t line_end = i;
                while (line_end < text.size() && text[line_end] != '\n')
                    ++line_end;
                result.append(text, i, line_end - i);
                i = line_end;
                continue;
            }

            if (!is_identifier_start(c))
            {
                result += c;
                ++i;
                continue;
            }

            size_t start = i++;
            while (i < text.size() && is_identifier_part(text[i]))
                ++i;
            const std::string name = text.substr(start, i - start);

            const auto macro_it = macros.find(name);
            if (macro_it == macros.end() || active.count(name))
            {
                result += name;
                continue;
            }

            const Macro& macro = macro_it->second;
            if (!macro.function_like)
            {
                active.insert(name);
                result += expand_macros(
                    macro.replacement,
                    macros,
                    active,
                    depth + 1
                );
                active.erase(name);
                continue;
            }

            size_t lookahead = i;
            while (lookahead < text.size() &&
                   std::isspace(static_cast<unsigned char>(text[lookahead])))
                ++lookahead;
            if (lookahead >= text.size() || text[lookahead] != '(')
            {
                result += name;
                continue;
            }

            std::vector<std::string> arguments;
            size_t close;
            if (!split_macro_arguments(text, lookahead, arguments, close))
            {
                result += name;
                continue;
            }

            if (arguments.size() == 1 &&
                arguments[0].empty() &&
                macro.parameters.empty())
            {
                arguments.clear();
            }
            if (arguments.size() != macro.parameters.size())
                throw std::runtime_error(
                    "Macro '" + name + "' expects " +
                    std::to_string(macro.parameters.size()) +
                    " argument(s), got " +
                    std::to_string(arguments.size())
                );

            active.insert(name);
            result += expand_macros(
                substitute_parameters(
                    macro.replacement,
                    macro.parameters,
                    arguments,
                    macros,
                    active,
                    depth
                ),
                macros,
                active,
                depth + 1
            );
            active.erase(name);
            i = close + 1;
        }

        return result;
    }

    std::string preprocess_macros(const std::string& source)
    {
        MacroMap macros;
        std::string result;
        std::vector<bool> conditional_active;
        std::vector<bool> conditional_taken;
        bool processing = true;

        size_t line_start = 0;
        while (line_start < source.size())
        {
            size_t line_end = source.find('\n', line_start);
            if (line_end == std::string::npos)
                line_end = source.size();

            std::string line = source.substr(line_start, line_end - line_start);
            if (!line.empty() && line.back() == '\r')
                line.pop_back();

            size_t directive = 0;
            while (directive < line.size() &&
                   (line[directive] == ' ' || line[directive] == '\t'))
                ++directive;

            if (directive < line.size() && line[directive] == '#')
            {
                size_t keyword = directive + 1;
                while (keyword < line.size() &&
                       std::isspace(static_cast<unsigned char>(line[keyword])))
                    ++keyword;
                size_t keyword_end = keyword;
                while (keyword_end < line.size() &&
                       std::isalpha(static_cast<unsigned char>(line[keyword_end])))
                    ++keyword_end;

                const std::string directive_name =
                    line.substr(keyword, keyword_end - keyword);

                if (directive_name == "ifdef" ||
                    directive_name == "ifndef")
                {
                    size_t position = keyword_end;
                    while (position < line.size() &&
                           std::isspace(static_cast<unsigned char>(line[position])))
                        ++position;
                    size_t name_end = position;
                    while (name_end < line.size() &&
                           is_identifier_part(line[name_end]))
                        ++name_end;
                    const std::string name =
                        line.substr(position, name_end - position);
                    if (name.empty())
                        throw std::runtime_error(
                            "Expected macro name after #" + directive_name
                        );

                    const bool parent_active =
                        conditional_active.empty()
                            ? true
                            : conditional_active.back();
                    const bool macro_defined = macros.count(name) != 0;
                    const bool taken =
                        parent_active &&
                        (directive_name == "ifdef"
                            ? macro_defined
                            : !macro_defined);

                    conditional_active.push_back(taken);
                    conditional_taken.push_back(taken);
                    processing = taken;

                    if (line_end < source.size())
                        result += '\n';
                    else
                        result += '\n';
                }
                else if (directive_name == "else")
                {
                    if (conditional_active.empty())
                        throw std::runtime_error(
                            "#else without matching #if"
                        );

                    const bool parent_active =
                        conditional_active.size() == 1
                            ? true
                            : conditional_active[conditional_active.size() - 2];
                    const bool taken =
                        parent_active &&
                        !conditional_taken.back();

                    conditional_taken.back() = true;
                    conditional_active.back() = taken;
                    processing = taken;

                    if (line_end < source.size())
                        result += '\n';
                    else
                        result += '\n';
                }
                else if (directive_name == "endif")
                {
                    if (conditional_active.empty())
                        throw std::runtime_error(
                            "#endif without matching #if"
                        );

                    conditional_active.pop_back();
                    conditional_taken.pop_back();
                    processing =
                        conditional_active.empty()
                            ? true
                            : conditional_active.back();

                    if (line_end < source.size())
                        result += '\n';
                    else
                        result += '\n';
                }
                else if (!processing)
                {
                    if (line_end < source.size())
                        result += '\n';
                    else
                        result += '\n';
                }
                else if (directive_name == "define")
                {
                    size_t position = keyword_end;
                    while (position < line.size() &&
                           std::isspace(static_cast<unsigned char>(line[position])))
                        ++position;

                    size_t name_start = position;
                    if (std::cmp_greater_equal(position, line.size()) ||
                        !is_identifier_start(line[position]))
                        throw std::runtime_error(
                            "Expected macro name after #define"
                        );
                    ++position;
                    while (position < line.size() &&
                           is_identifier_part(line[position]))
                        ++position;

                    const std::string name =
                        line.substr(name_start, position - name_start);
                    Macro macro;

                    if (std::cmp_less(position, line.size()) && line[position] == '(')
                    {
                        macro.function_like = true;
                        ++position;
                        while (std::cmp_less(position, line.size()) &&
                               line[position] != ')')
                        {
                            while (std::cmp_less(position, line.size()) &&
                                   std::isspace(static_cast<unsigned char>(line[position])))
                                ++position;
                            size_t parameter_name_start = position;
                            if (std::cmp_greater_equal(position, line.size()) ||
                                !is_identifier_start(line[position]))
                                throw std::runtime_error(
                                    "Invalid parameter in macro '" + name + "'"
                                );
                            ++position;
                            while (position < line.size() &&
                                   is_identifier_part(line[position]))
                                ++position;
                            macro.parameters.push_back(
                                line.substr(
                                    parameter_name_start,
                                    position - parameter_name_start
                                )
                            );
                            while (std::cmp_less(position, line.size()) &&
                                   std::isspace(static_cast<unsigned char>(line[position])))
                                ++position;
                            if (std::cmp_less(position, line.size()) &&
                                line[position] == ',')
                            {
                                ++position;
                                continue;
                            }
                            if (std::cmp_less(position, line.size()) &&
                                line[position] != ')')
                                throw std::runtime_error(
                                    "Invalid parameter list in macro '" + name + "'"
                                );
                        }
                        if (std::cmp_less_equal(line.size(), position))
                            throw std::runtime_error(
                                "Unterminated parameter list in macro '" + name + "'"
                            );
                        ++position;
                    }

                    while (std::cmp_less(position, line.size()) &&
                           std::isspace(static_cast<unsigned char>(line[position])))
                        ++position;
                    macro.replacement =
                        trim(line.substr(position));
                    macros[name] = std::move(macro);

                    if (std::cmp_less(line_end, source.size()))
                        result += '\n';
                    else
                        result += '\n';
                }
                else if (directive_name == "undef")
                {
                    size_t position = keyword_end;
                    while (std::cmp_less(position, line.size()) &&
                           std::isspace(static_cast<unsigned char>(line[position])))
                        ++position;
                    size_t name_end = position;
                    while (std::cmp_less(name_end, line.size()) &&
                           is_identifier_part(line[name_end]))
                        ++name_end;
                    macros.erase(line.substr(position, name_end - position));
                    result += '\n';
                }
                else
                {
                    result += line;
                    if (std::cmp_less(line_end, source.size()))
                        result += '\n';
                }
            }
            else
            {
                std::unordered_set<std::string> active;
                result += expand_macros(
                    line,
                    macros,
                    active,
                    0
                );
                if (std::cmp_less(line_end, source.size()))
                    result += '\n';
            }

            if (std::cmp_equal(line_end, source.size()))
                break;
            line_start = line_end + 1;
        }

        return result;
    }
}

Lexer::Lexer(const std::string& source)
    : source(source)
{
}

std::vector<Token> Lexer::tokenize()
{
    source = preprocess_macros(source);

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
            else if (word == "unsigned")
                type = TokenType::Unsigned;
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
