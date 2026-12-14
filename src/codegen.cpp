#include "codegen.hpp"

#include <algorithm>
#include <stdexcept>
#include <sstream>
#include <unordered_set>

std::string CodeGenerator::next_label()
{
    return ".L" + std::to_string(label_counter++);
}

const std::vector<std::pair<std::string, std::string>>&
CodeGenerator::inline_c_blocks() const
{
    return c_blocks;
}

std::string CodeGenerator::substitute_assembly_variables(
    const std::string& assembly
) const
{
    std::string result;
    size_t position = 0;

    while (true)
    {
        const size_t reference = assembly.find("$(", position);
        if (reference == std::string::npos)
        {
            result.append(assembly, position, std::string::npos);
            break;
        }

        result.append(assembly, position, reference - position);
        const size_t end = assembly.find(')', reference + 2);
        if (end == std::string::npos)
            throw std::runtime_error(
                "Unterminated assembly variable reference"
            );

        const std::string name =
            assembly.substr(reference + 2, end - reference - 2);
        const auto variable = variable_offsets.find(name);
        if (variable == variable_offsets.end())
            throw std::runtime_error(
                "Unknown variable in assembly: " + name
            );

        result +=
            "[rbp" + std::to_string(variable->second) + "]";
        position = end + 1;
    }

    return result;
}

std::string CodeGenerator::get_string_label(
    const std::string& value
)
{
    auto it = string_labels.find(value);

    if (it != string_labels.end())
        return it->second;

    std::string label =
        "__pyc_str" + std::to_string(string_counter++);

    string_labels[value] = label;

    return label;
}

std::string CodeGenerator::function_symbol(const std::string& name) const
{
    if (name.find('.') == std::string::npos)
        return name;

    std::string symbol = "__pya_ns";
    size_t start = 0;
    while (start <= name.size())
    {
        const size_t end = name.find('.', start);
        const std::string part = name.substr(
            start,
            end == std::string::npos ? std::string::npos : end - start
        );
        symbol += "_" + std::to_string(part.size()) + "_" + part;
        if (std::cmp_equal(end, std::string::npos))
            break;
        start = end + 1;
    }
    return symbol;
}

void CodeGenerator::collect_string_expression(
    const Expression& expression
)
{
    if (expression.type == Expression::String)
    {
        get_string_label(expression.string_value);
    }

    if (expression.left)
        collect_string_expression(*expression.left);

    if (expression.right)
        collect_string_expression(*expression.right);

    for (const auto& argument : expression.arguments)
        collect_string_expression(*argument);
}

void CodeGenerator::collect_string_statements(
    const std::vector<Statement>& statements
)
{
    for (const auto& statement : statements)
    {
        if (statement.expression)
            collect_string_expression(*statement.expression);

        if (statement.condition)
            collect_string_expression(*statement.condition);

        if (statement.target)
            collect_string_expression(*statement.target);

        for (const auto& argument : statement.constructor_arguments)
            collect_string_expression(*argument);

        collect_string_statements(statement.body);
        collect_string_statements(statement.else_body);
    }
}

void CodeGenerator::collect_strings(const Program& program)
{
    string_labels.clear();
    string_counter = 0;

    for (const auto& function : program.functions)
        collect_string_statements(function.body);
    for (const auto& name_space : program.namespaces)
        for (const auto& function : name_space.functions)
            collect_string_statements(function.body);
    for (const auto& definition : program.classes)
        for (const auto& method : definition.methods)
            collect_string_statements(method.body);
    for (const auto& name_space : program.namespaces)
        for (const auto& definition : name_space.classes)
            for (const auto& method : definition.methods)
                collect_string_statements(method.body);
}

void CodeGenerator::collect_inline_c_statements(
    const std::vector<Statement>& statements
)
{
    for (const auto& statement : statements)
    {
        if (statement.type == Statement::C11)
        {
            c_blocks.push_back({
                "__pyc_c" + std::to_string(c_counter++),
                statement.c
            });
        }

        collect_inline_c_statements(statement.body);
        collect_inline_c_statements(statement.else_body);
    }
}

void CodeGenerator::collect_variables(
    const std::vector<Statement>& statements
)
{
    for (const auto& statement : statements)
    {
        if (statement.type == Statement::VariableDeclaration)
        {
            if (variable_offsets.count(statement.name))
                throw std::runtime_error(
                    "Duplicate variable: " + statement.name
                );

            const std::string type = resolve_type(statement.declared_type);
            auto structure = structs.find(type);
            int size = 8;
            const size_t array = type.find('[');
            if (array != std::string::npos)
            {
                const std::string element = type.substr(0, array);
                int element_size = 4;
                if (element == "char")
                    element_size = 1;
                else
                {
                    auto element_structure = structs.find(element);
                    if (element_structure != structs.end())
                        element_size = std::max(
                            8,
                            static_cast<int>(
                                element_structure->second.fields.size()
                            ) * 8
                        );
                }

                const std::string dimensions = type.substr(
                    array + 1,
                    type.find(']', array) - array - 1
                );
                if (!dimensions.empty())
                    size = std::max(
                        1,
                        std::stoi(dimensions)
                    ) * element_size;
                else if (statement.expression &&
                         statement.expression->type ==
                             Expression::ArrayLiteral)
                {
                    size = static_cast<int>(
                        statement.expression->arguments.size()
                    ) * element_size;
                    stack_size += size;
                    size = 8;
                }
                else
                    size = 8;
            }
            else
            {
                size = structure == structs.end()
                    ? 8
                    : std::max(
                        8,
                        static_cast<int>(structure->second.fields.size()) * 8
                    );
            }
            stack_size += size;
            variable_offsets[statement.name] = -stack_size;
            variable_types[statement.name] = statement.declared_type;
        }

        collect_variables(statement.body);
        collect_variables(statement.else_body);
    }
}

void CodeGenerator::generate_expression(
    const Expression& expression
)
{
    switch (expression.type)
    {
        case Expression::ArrayLiteral:
        {
            throw std::runtime_error(
                "Array literals are only supported in variable initializers"
            );
        }

        case Expression::Integer:
        {
            output +=
                "    mov eax, " +
                std::to_string(expression.value) + "\n";
            break;
        }

        case Expression::Character:
        {
            output +=
                "    mov eax, " +
                std::to_string(expression.character_value) + "\n";
            break;
        }

        case Expression::String:
        {
            std::string label =
                get_string_label(expression.string_value);

            output +=
                "    lea rax, [rel " + label + "]\n";

            break;
        }

        case Expression::Variable:
        {
            auto it = variable_offsets.find(expression.name);

            if (it == variable_offsets.end())
                throw std::runtime_error(
                    "Unknown variable: " + expression.name
                );

            auto type = variable_types.find(expression.name);
            if (type != variable_types.end() &&
                resolve_type(type->second).find('[') != std::string::npos &&
                resolve_type(type->second).find("[]") == std::string::npos)
                output +=
                    "    lea rax, [rbp" +
                    std::to_string(it->second) + "]\n";
            else if (type != variable_types.end() &&
                is_pointer_type(type->second))
                output +=
                    "    mov rax, qword [rbp" +
                    std::to_string(it->second) + "]\n";
            else
                output +=
                    "    mov eax, dword [rbp" +
                    std::to_string(it->second) + "]\n";

            break;
        }

        case Expression::PostIncrement:
        case Expression::PostDecrement:
        {
            const std::string& name = expression.left->name;
            auto offset = variable_offsets.find(name);
            if (offset == variable_offsets.end())
                throw std::runtime_error("Unknown variable: " + name);

            const std::string type =
                resolve_type(variable_types.at(name));
            const bool pointer = is_pointer_type(type);
            int increment = 1;
            if (pointer && type != "char[]" && type != "str" &&
                type != "char*")
            {
                const std::string pointee_type =
                    type.substr(0, type.size() - 1);
                increment = is_pointer_type(pointee_type)
                    ? 8
                    : pointee_type == "char" ? 1 : 4;
            }

            const std::string size = pointer ? "qword" : "dword";
            const std::string accumulator = pointer ? "rax" : "eax";
            output +=
                "    mov " + accumulator + ", " + size +
                " [rbp" + std::to_string(offset->second) + "]\n";
            output +=
                "    " +
                std::string(expression.type == Expression::PostIncrement
                    ? "add "
                    : "sub ") +
                size + " [rbp" + std::to_string(offset->second) + "], " +
                std::to_string(increment) + "\n";
            break;
        }

        case Expression::Binary:
        {
            generate_expression(*expression.left);
            output += "    push rax\n";
            temporary_stack_depth += 8;

            generate_expression(*expression.right);

            const auto is_string_type = [this](const std::string& type) {
                const std::string resolved = resolve_type(type);
                return resolved == "char[]" || resolved == "str" ||
                    resolved == "char*";
            };
            const bool string_comparison =
                (expression.op == "==" || expression.op == "!=") &&
                is_string_type(expression_type(*expression.left)) &&
                is_string_type(expression_type(*expression.right));

            if (string_comparison)
            {
                const std::string compare_label = next_label();
                const std::string equal_label = next_label();
                const std::string not_equal_label = next_label();
                const std::string done_label = next_label();
                const bool equality = expression.op == "==";

                output +=
                    "    mov r10, rax\n"
                    "    pop rax\n" +
                    compare_label + ":\n"
                    "    movzx ecx, byte [rax]\n"
                    "    movzx edx, byte [r10]\n"
                    "    cmp ecx, edx\n"
                    "    jne " + not_equal_label + "\n"
                    "    test ecx, ecx\n"
                    "    je " + equal_label + "\n"
                    "    inc rax\n"
                    "    inc r10\n"
                    "    jmp " + compare_label + "\n" +
                    not_equal_label + ":\n"
                    "    mov eax, " + (equality ? "0\n" : "1\n") +
                    "    jmp " + done_label + "\n" +
                    equal_label + ":\n"
                    "    mov eax, " + (equality ? "1\n" : "0\n") +
                    done_label + ":\n";
                temporary_stack_depth -= 8;
                break;
            }

            const bool pointer_comparison =
                (expression.op == "==" || expression.op == "!=" ||
                 expression.op == ">" || expression.op == "<" ||
                 expression.op == ">=" || expression.op == "<=") &&
                (is_pointer_type(expression_type(*expression.left)) ||
                 is_pointer_type(expression_type(*expression.right)));
            const bool unsigned_integer =
                resolve_type(expression_type(*expression.left)) ==
                    "unsigned int" ||
                resolve_type(expression_type(*expression.right)) ==
                    "unsigned int";
            output += pointer_comparison
                ? "    mov r10, rax\n"
                  "    pop rax\n"
                : "    mov r10d, eax\n"
                  "    pop rax\n";
            temporary_stack_depth -= 8;

            if (expression.op == "+")
            {
                output += "    add eax, r10d\n";
            }
            else if (expression.op == "-")
            {
                output += "    sub eax, r10d\n";
            }
            else if (expression.op == "*")
            {
                output += "    imul eax, r10d\n";
            }
            else if (expression.op == "/")
            {
                output += unsigned_integer
                    ? "    xor edx, edx\n"
                      "    div r10d\n"
                    : "    cdq\n"
                      "    idiv r10d\n";
            }
            else if (expression.op == "%")
            {
                output += unsigned_integer
                    ? "    xor edx, edx\n"
                      "    div r10d\n"
                      "    mov eax, edx\n"
                    : "    cdq\n"
                      "    idiv r10d\n"
                      "    mov eax, edx\n";
            }
            else if (expression.op == "**")
            {
                const std::string done_label = next_label();
                const std::string negative_label = next_label();
                const std::string loop_label = next_label();
                output +=
                    "    mov r11d, eax\n"
                    "    mov eax, 1\n"
                    "    cmp r10d, 0\n"
                    "    jl " + negative_label + "\n"
                    "    je " + done_label + "\n" +
                    loop_label + ":\n"
                    "    imul eax, r11d\n"
                    "    dec r10d\n"
                    "    jnz " + loop_label + "\n" +
                    "    jmp " + done_label + "\n" +
                    negative_label + ":\n"
                    "    mov eax, 0\n" +
                    done_label + ":\n";
            }
            else
            {
                output += pointer_comparison
                    ? "    cmp rax, r10\n"
                    : "    cmp eax, r10d\n";

                if (expression.op == "==")
                    output += "    sete al\n";
                else if (expression.op == "!=")
                    output += "    setne al\n";
                else if (expression.op == ">")
                    output += pointer_comparison
                        ? "    seta al\n"
                        : unsigned_integer
                            ? "    seta al\n"
                            : "    setg al\n";
                else if (expression.op == "<")
                    output += pointer_comparison
                        ? "    setb al\n"
                        : unsigned_integer
                            ? "    setb al\n"
                            : "    setl al\n";
                else if (expression.op == ">=")
                    output += pointer_comparison
                        ? "    setae al\n"
                        : unsigned_integer
                            ? "    setae al\n"
                            : "    setge al\n";
                else if (expression.op == "<=")
                    output += pointer_comparison
                        ? "    setbe al\n"
                        : unsigned_integer
                            ? "    setbe al\n"
                            : "    setle al\n";
                else
                    throw std::runtime_error(
                        "Unsupported binary operator: " + expression.op
                    );

                output += "    movzx eax, al\n";
            }

            break;
        }

        case Expression::AddressOf:
        {
            if (expression.left->type == Expression::Member)
                generate_member_address(*expression.left);
            else if (expression.left->type == Expression::Index)
                generate_index_address(*expression.left);
            else if (expression.left->type == Expression::Dereference)
                generate_expression(*expression.left->left);
            else
            {
                auto it = variable_offsets.find(expression.left->name);
                if (it == variable_offsets.end())
                    throw std::runtime_error(
                        "Unknown variable: " + expression.left->name
                    );
                output += "    lea rax, [rbp" +
                    std::to_string(it->second) + "]\n";
            }
            break;
        }

        case Expression::Dereference:
        {
            generate_expression(*expression.left);
            const std::string type = expression_type(expression);
            if (is_pointer_type(type))
                output += "    mov rax, qword [rax]\n";
            else if (type == "char")
                output += "    movzx eax, byte [rax]\n";
            else
                output += "    mov eax, dword [rax]\n";
            break;
        }

        case Expression::Index:
        {
            generate_index_address(expression);
            const std::string type = expression_type(expression);
            if (is_pointer_type(type))
                output += "    mov rax, qword [rax]\n";
            else if (type == "char")
                output += "    movzx eax, byte [rax]\n";
            else
                output += "    mov eax, dword [rax]\n";
            break;
        }

        case Expression::Member:
        {
            generate_member_address(expression);
            const std::string type = expression_type(expression);
            if (is_pointer_type(type))
                output += "    mov rax, qword [rax]\n";
            else if (type == "char")
                output += "    movzx eax, byte [rax]\n";
            else
                output += "    mov eax, dword [rax]\n";
            break;
        }

        case Expression::Call:
        {
            generate_call(expression);
            break;
        }
    }
}

void CodeGenerator::generate_member_address(const Expression& expression)
{
    std::string structure_type =
        resolve_type(expression_type(*expression.left));
    const bool pointer = is_pointer_type(structure_type);
    if (pointer)
    {
        const size_t pointer_start = structure_type.find_first_of('*');
        if (pointer_start != std::string::npos)
            structure_type = structure_type.substr(0, pointer_start);
    }
    auto structure = structs.find(structure_type);
    if (structure == structs.end())
        throw std::runtime_error("Member access requires an object type");

    int field_offset = 0;
    bool found = false;
    for (const auto& field : structure->second.fields)
    {
        if (field.name == expression.name)
        {
            found = true;
            break;
        }
        field_offset += 8;
    }
    if (!found)
        throw std::runtime_error(
            "Unknown field " + expression.name + " in struct " +
            structure_type
        );

    if (expression.left->type == Expression::Variable)
    {
        auto variable = variable_offsets.find(expression.left->name);
        if (variable == variable_offsets.end())
            throw std::runtime_error(
                "Unknown variable: " + expression.left->name
            );
        if (pointer)
        {
            generate_expression(*expression.left);
            if (field_offset != 0)
                output += "    add rax, " +
                    std::to_string(field_offset) + "\n";
        }
        else
            output += "    lea rax, [rbp" +
                std::to_string(variable->second + field_offset) + "]\n";
    }
    else if (expression.left->type == Expression::Member)
    {
        generate_member_address(*expression.left);
        if (is_pointer_type(expression_type(*expression.left)))
            output += "    mov rax, qword [rax]\n";
        if (field_offset != 0)
            output += "    add rax, " + std::to_string(field_offset) + "\n";
    }
    else if (expression.left->type == Expression::Dereference)
    {
        generate_expression(*expression.left->left);
        if (field_offset != 0)
            output += "    add rax, " + std::to_string(field_offset) + "\n";
    }
    else
        throw std::runtime_error("Unsupported struct member base");
}

void CodeGenerator::generate_index_address(const Expression& expression)
{
    generate_expression(*expression.left);
    output += "    push rax\n";
    temporary_stack_depth += 8;
    generate_expression(*expression.right);
    output += "    movsxd r10, eax\n"
              "    pop rax\n";
    temporary_stack_depth -= 8;

    const std::string type = expression_type(expression);
    const int element_size = is_pointer_type(type)
        ? 8
        : type == "char" ? 1 : 4;
    output += "    lea rax, [rax+r10*" +
        std::to_string(element_size) + "]\n";
}

void CodeGenerator::generate_call(const Expression& expr)
{
    const std::string call_name = method_name(expr);
    const bool is_method = call_name != expr.name;
    const std::string receiver = is_method
        ? expr.name.substr(0, expr.name.rfind('.'))
        : "";
    generate_call_to(call_name, expr.arguments, receiver);
}

void CodeGenerator::generate_call_to(
    const std::string& name,
    const std::vector<std::unique_ptr<Expression>>& arguments,
    const std::string& receiver
)
{
    static const char* registers[] = {
        "rdi", "rsi", "rdx", "rcx", "r8", "r9"
    };

    const size_t parameter_count =
        arguments.size() + (receiver.empty() ? 0 : 1);
    if (parameter_count > 6)
        throw std::runtime_error("Maximum of 6 arguments supported");

    const int padding =
        (temporary_stack_depth + static_cast<int>(parameter_count) * 8) % 16
            ? 8
            : 0;
    if (padding)
    {
        output += "    sub rsp, 8\n";
        temporary_stack_depth += 8;
    }

    if (!receiver.empty())
    {
        const auto variable = variable_offsets.find(receiver);
        if (variable == variable_offsets.end())
            throw std::runtime_error("Unknown method receiver: " + receiver);
        const std::string type = resolve_type(variable_types.at(receiver));
        if (is_pointer_type(type))
            output += "    mov rax, qword [rbp" +
                std::to_string(variable->second) + "]\n";
        else
            output += "    lea rax, [rbp" +
                std::to_string(variable->second) + "]\n";
        output += "    push rax\n";
        temporary_stack_depth += 8;
    }

    for (const auto& argument : arguments)
    {
        generate_expression(*argument);
        output += "    push rax\n";
        temporary_stack_depth += 8;
    }

    for (size_t i = 0; i < parameter_count; ++i)
    {
        const size_t stack_index = parameter_count - i - 1;
        const size_t stack_offset = stack_index * 8;
        output += "    mov " + std::string(registers[i]) +
            ", qword [rsp+" + std::to_string(stack_offset) + "]\n";
    }

    const auto external = external_symbols.find(name);
    output += "    call " +
        (external == external_symbols.end()
            ? function_symbol(name)
            : external->second);

    if (external_functions.count(name))
        output += " wrt ..plt";

    output += "\n";

    const int cleanup = padding + static_cast<int>(parameter_count) * 8;
    if (cleanup)
    {
        output += "    add rsp, " + std::to_string(cleanup) + "\n";
        temporary_stack_depth -= cleanup;
    }
}

std::string CodeGenerator::method_name(
    const Expression& expression
) const
{
    const size_t separator = expression.name.rfind('.');
    if (separator == std::string::npos)
        return expression.name;

    const std::string receiver = expression.name.substr(0, separator);
    if (receiver.find('.') != std::string::npos ||
        !variable_types.count(receiver))
        return expression.name;

    std::string type = resolve_type(variable_types.at(receiver));
    const size_t pointer = type.find_first_of('*');
    if (pointer != std::string::npos)
        type = type.substr(0, pointer);
    if (!classes.count(type))
        return expression.name;

    return type + expression.name.substr(separator);
}

bool CodeGenerator::is_pointer_expression(
    const Expression& expression
) const
{
    return is_pointer_type(expression_type(expression));
}

bool CodeGenerator::is_pointer_type(const std::string& type) const
{
    const std::string resolved = resolve_type(type);
    return (!resolved.empty() && resolved.back() == '*') ||
        resolved == "char[]" || resolved == "str" ||
        resolved.find('[') != std::string::npos;
}

std::string CodeGenerator::resolve_type(const std::string& type) const
{
    if (type == "char[]" || type == "str")
        return type;
    const size_t pointer_start = type.find_first_of('*');
    std::string base = type.substr(0, pointer_start);
    std::string suffix = pointer_start == std::string::npos
        ? ""
        : type.substr(pointer_start);
    std::unordered_map<std::string, bool> seen;
    while (typedefs.count(base))
    {
        if (seen.count(base))
            return "";
        seen[base] = true;
        const std::string& target = typedefs.at(base);
        const size_t target_pointer = target.find_first_of('*');
        base = target.substr(0, target_pointer);
        if (target == "char[]" || target == "str")
            return target + suffix;
        if (target_pointer != std::string::npos)
            suffix.insert(0, target.substr(target_pointer));
    }
    return base + suffix;
}

bool CodeGenerator::is_struct_type(const std::string& type) const
{
    return structs.count(resolve_type(type)) != 0;
}

std::string CodeGenerator::expression_type(
    const Expression& expression
) const
{
    switch (expression.type)
    {
        case Expression::ArrayLiteral:
            if (expression.arguments.empty())
                return "";
            return expression_type(*expression.arguments.front()) + "[]";
        case Expression::Integer:
            return "int";
        case Expression::Character:
            return "char";
        case Expression::String:
            return "char[]";
        case Expression::Variable:
        {
            auto type = variable_types.find(expression.name);
            return type == variable_types.end()
                ? ""
                : resolve_type(type->second);
        }
        case Expression::Member:
        {
            std::string structure_type =
                resolve_type(expression_type(*expression.left));
            const size_t pointer = structure_type.find_first_of('*');
            if (pointer != std::string::npos)
                structure_type = structure_type.substr(0, pointer);
            auto structure = structs.find(structure_type);
            if (structure != structs.end())
            {
                for (const auto& field : structure->second.fields)
                {
                    if (field.name == expression.name)
                        return resolve_type(field.type);
                }
            }
            return "";
        }
        case Expression::Binary:
            return "int";
        case Expression::PostIncrement:
        case Expression::PostDecrement:
            return expression_type(*expression.left);
        case Expression::Call:
        {
            auto type = function_return_types.find(method_name(expression));
            return type == function_return_types.end()
                ? ""
                : resolve_type(type->second);
        }
        case Expression::AddressOf:
            return expression_type(*expression.left) + "*";
        case Expression::Dereference:
        {
            const std::string type = expression_type(*expression.left);
            if (!type.empty() && type.back() == '*')
                return type.substr(0, type.size() - 1);
            if (type == "char[]" || type == "str")
                return "char";
            const size_t array = type.find('[');
            if (array != std::string::npos)
                return type.substr(0, array);
            return "";
        }
        case Expression::Index:
        {
            const std::string type = expression_type(*expression.left);
            if (!type.empty() && type.back() == '*')
                return type.substr(0, type.size() - 1);
            if (type == "char[]" || type == "str")
                return "char";
            const size_t array = type.find('[');
            if (array != std::string::npos)
                return type.substr(0, array);
            return "";
        }
    }

    return "";
}

void CodeGenerator::generate_statement(
    const Statement& statement
)
{
    switch (statement.type)
    {
        case Statement::VariableDeclaration:
        case Statement::Assignment:
        {
            if (statement.type == Statement::VariableDeclaration)
            {
                const std::string type =
                    resolve_type(statement.declared_type);
                auto class_definition = classes.find(type);
                if (class_definition != classes.end())
                {
                    const int offset = variable_offsets.at(statement.name);
                    const size_t storage_size = std::max<size_t>(
                        1,
                        class_definition->second->fields.size()
                    );
                    for (size_t i = 0; i < storage_size; ++i)
                    {
                        output +=
                            "    mov qword [rbp" +
                            std::to_string(offset +
                                static_cast<int>(i * 8)) +
                            "], 0\n";
                    }

                    const std::string constructor = type + ".init";
                    if (function_return_types.count(constructor))
                        generate_call_to(
                            constructor,
                            statement.constructor_arguments,
                            statement.name
                        );
                    break;
                }

                if (statement.expression &&
                    statement.expression->type == Expression::ArrayLiteral &&
                    type.find('[') != std::string::npos)
                {
                    const size_t array = type.find('[');
                    const std::string element = type.substr(0, array);
                    int element_size = element == "char" ? 1 : 4;
                    const int offset = variable_offsets.at(statement.name);
                    const bool fixed = type.find("[]") == std::string::npos;
                    const int data_offset =
                        fixed ? offset : offset + 8;

                    for (size_t i = 0;
                         i < statement.expression->arguments.size();
                         ++i)
                    {
                        generate_expression(
                            *statement.expression->arguments[i]
                        );
                        const int element_offset =
                            data_offset - static_cast<int>(i) * element_size;
                        if (element == "char")
                            output +=
                                "    mov byte [rbp" +
                                std::to_string(element_offset) +
                                "], al\n";
                        else
                            output +=
                                "    mov dword [rbp" +
                                std::to_string(element_offset) +
                                "], eax\n";
                    }

                    if (!fixed)
                    {
                        output +=
                            "    lea rax, [rbp" +
                            std::to_string(data_offset) + "]\n"
                            "    mov qword [rbp" +
                            std::to_string(offset) + "], rax\n";
                    }
                    break;
                }
            }

            if (statement.expression)
                generate_expression(*statement.expression);
            else
                break;

            if (statement.type == Statement::Assignment &&
                (statement.target->type == Expression::Dereference ||
                 statement.target->type == Expression::Index ||
                 statement.target->type == Expression::Member))
            {
                output += "    push rax\n";
                temporary_stack_depth += 8;
                if (statement.target->type == Expression::Index)
                    generate_index_address(*statement.target);
                else if (statement.target->type == Expression::Member)
                    generate_member_address(*statement.target);
                else
                    generate_expression(*statement.target->left);
                output += "    mov r10, rax\n"
                          "    pop rax\n";
                temporary_stack_depth -= 8;
                const std::string target_type =
                    expression_type(*statement.target);
                if (is_pointer_type(target_type))
                    output += "    mov qword [r10], rax\n";
                else if (target_type == "char")
                    output += "    mov byte [r10], al\n";
                else
                    output += "    mov dword [r10], eax\n";
            }
            else
            {
                const std::string& name = statement.type ==
                    Statement::VariableDeclaration
                    ? statement.name
                    : statement.target->name;
                auto it = variable_offsets.find(name);
                if (it == variable_offsets.end())
                    throw std::runtime_error("Unknown variable: " + name);

                if (is_pointer_type(variable_types.at(name)))
                    output +=
                        "    mov qword [rbp" +
                        std::to_string(it->second) + "], rax\n";
                else
                    output +=
                        "    mov dword [rbp" +
                        std::to_string(it->second) + "], eax\n";
            }

            break;
        }

        case Statement::Return:
        {
            generate_expression(*statement.expression);

            output +=
                "    leave\n"
                "    ret\n";

            break;
        }

        case Statement::ExpressionStatement:
        {
            generate_expression(*statement.expression);
            break;
        }

        case Statement::Assembly:
        {
            output += substitute_assembly_variables(statement.assembly);
            break;
        }

        case Statement::C11:
        {
            if (c_counter >= static_cast<int>(c_blocks.size()))
                throw std::runtime_error("Missing inline C block");

            output += "    call " + c_blocks[c_counter++].first + "\n";
            break;
        }

        case Statement::Break:
        {
            if (loop_labels.empty())
                throw std::runtime_error("'break' outside loop");

            output += "    jmp " + loop_labels.back().second + "\n";
            break;
        }

        case Statement::Continue:
        {
            if (loop_labels.empty())
                throw std::runtime_error("'continue' outside loop");

            output += "    jmp " + loop_labels.back().first + "\n";
            break;
        }

        case Statement::If:
        {
            std::string false_label = next_label();
            std::string end_label = next_label();

            generate_expression(*statement.condition);

            output +=
                "    test eax, eax\n"
                "    jz " + false_label + "\n";

            generate_statements(statement.body);

            if (!statement.else_body.empty())
                output += "    jmp " + end_label + "\n";

            output += false_label + ":\n";

            generate_statements(statement.else_body);

            if (!statement.else_body.empty())
                output += end_label + ":\n";

            break;
        }

        case Statement::While:
        {
            std::string start_label = next_label();
            std::string end_label = next_label();

            output += start_label + ":\n";

            generate_expression(*statement.condition);

            output +=
                "    test eax, eax\n"
                "    jz " + end_label + "\n";

            loop_labels.emplace_back(start_label, end_label);
            generate_statements(statement.body);
            loop_labels.pop_back();

            output += "    jmp " + start_label + "\n";
            output += end_label + ":\n";

            break;
        }

        case Statement::Label:
        {
            output += ".L" + statement.name + ":\n";
            break;
        }

        case Statement::Goto:
        {
            output += "    jmp .L" + statement.name + "\n";
            break;
        }
    }
}

void CodeGenerator::generate_statements(
    const std::vector<Statement>& statements
)
{
    for (const auto& statement : statements)
        generate_statement(statement);
}

void CodeGenerator::generate_function(
    const Function& function,
    const std::string& name,
    const std::string& self_type
)
{
    variable_offsets.clear();
    variable_types.clear();
    loop_labels.clear();
    stack_size = 0;
    temporary_stack_depth = 0;

    // Allocate stack slots for parameters first.
    if (!self_type.empty())
    {
        stack_size += 8;
        variable_offsets["self"] = -stack_size;
        variable_types["self"] = self_type;
    }
    for (const auto& parameter : function.parameter_names)
    {
        stack_size += 8;
        variable_offsets[parameter] = -stack_size;
    }

    for (size_t i = 0; i < function.parameter_names.size(); ++i)
        variable_types[function.parameter_names[i]] =
            function.parameter_types[i];

    // Allocate stack slots for local variables.
    collect_variables(function.body);

    int aligned_stack_size =
        ((stack_size + 15) / 16) * 16;

    const std::string symbol = function_symbol(name);
    output +=
        "global " + symbol + "\n"
        + symbol + ":\n"
        "    push rbp\n"
        "    mov rbp, rsp\n";

    if (aligned_stack_size > 0)
    {
        output +=
            "    sub rsp, " +
            std::to_string(aligned_stack_size) + "\n";
    }

    static const char* parameter_registers[] = {
        "edi", "esi", "edx", "ecx", "r8d", "r9d"
    };
    static const char* parameter_registers64[] = {
        "rdi", "rsi", "rdx", "rcx", "r8", "r9"
    };

    // Save incoming parameters to their stack slots.
    if (!self_type.empty())
        output +=
            "    mov qword [rbp" +
            std::to_string(variable_offsets.at("self")) + "], rdi\n";

    for (size_t i = 0; i < function.parameter_names.size(); ++i)
    {
        int offset = variable_offsets.at(
            function.parameter_names[i]
        );
        const size_t register_index = i + (self_type.empty() ? 0 : 1);

        if (is_pointer_type(function.parameter_types[i]))
            output +=
                "    mov qword [rbp" +
                std::to_string(offset) + "], " +
                parameter_registers64[register_index] + "\n";
        else
            output +=
                "    mov dword [rbp" +
                std::to_string(offset) + "], " +
                parameter_registers[register_index] + "\n";
    }

    generate_statements(function.body);

    output +=
        "    xor eax, eax\n"
        "    leave\n"
        "    ret\n";
}

std::string CodeGenerator::generate(const Program& program)
{

    external_functions.clear();
    external_symbols.clear();
    function_return_types.clear();
    typedefs.clear();
    structs.clear();
    classes.clear();

    for (const auto& definition : program.typedefs)
        typedefs[definition.name] = definition.target_type;
    for (const auto& definition : program.structs)
        structs[definition.name] = definition;
    for (const auto& definition : program.classes)
    {
        classes[definition.name] = &definition;
        structs[definition.name] = {
            definition.name,
            definition.fields
        };
        for (const auto& method : definition.methods)
            function_return_types[
                definition.name + "." + method.name
            ] = method.return_type;
    }
    for (const auto& name_space : program.namespaces)
    {
        for (const auto& definition : name_space.typedefs)
            typedefs[name_space.name + "." + definition.name] =
                definition.target_type;
        for (const auto& definition : name_space.structs)
        {
            StructDefinition scoped = definition;
            scoped.name = name_space.name + "." + definition.name;
            structs[scoped.name] = std::move(scoped);
        }
        for (const auto& definition : name_space.classes)
        {
            const std::string class_name =
                name_space.name + "." + definition.name;
            classes[class_name] = &definition;
            structs[class_name] = {
                class_name,
                definition.fields
            };
            for (const auto& method : definition.methods)
                function_return_types[
                    class_name + "." + method.name
                ] = method.return_type;
        }
    }

    for (const auto& external : program.externals)
    {
        external_functions[external.name] = true;
        external_symbols[external.name] = external.name;
        function_return_types[external.name] = external.return_type;
    }
    for (const auto& function : program.functions)
        function_return_types[function.name] = function.return_type;
    for (const auto& name_space : program.namespaces)
    {
        for (const auto& external : name_space.externals)
        {
            const std::string name = name_space.name + "." + external.name;
            external_functions[name] = true;
            external_symbols[name] = external.name;
            function_return_types[name] = external.return_type;
        }
        for (const auto& function : name_space.functions)
            function_return_types[name_space.name + "." + function.name] =
                function.return_type;
    }
    output.clear();
    label_counter = 0;
    c_counter = 0;
    c_blocks.clear();

    collect_strings(program);

    c_blocks.clear();
    c_counter = 0;
    for (const auto& function : program.functions)
        collect_inline_c_statements(function.body);
    for (const auto& name_space : program.namespaces)
        for (const auto& function : name_space.functions)
            collect_inline_c_statements(function.body);
    for (const auto& definition : program.classes)
        for (const auto& method : definition.methods)
            collect_inline_c_statements(method.body);
    for (const auto& name_space : program.namespaces)
        for (const auto& definition : name_space.classes)
            for (const auto& method : definition.methods)
                collect_inline_c_statements(method.body);
    c_counter = 0;

    // External symbols.
    std::unordered_set<std::string> declared_externals;
    for (const auto& external : program.externals)
        declared_externals.insert(external.name);
    for (const auto& name_space : program.namespaces)
        for (const auto& external : name_space.externals)
            declared_externals.insert(external.name);
    for (const auto& external : declared_externals)
        output += "extern " + external + "\n";
    for (const auto& block : c_blocks)
        output += "extern " + block.first + "\n";

    output += "\n";

    // Read-only string data.
    if (!string_labels.empty())
    {
        output += "section .rodata\n";

        for (const auto& [value, label] : string_labels)
        {
            output += label + ":\n";
            output += "    db ";

            if (value.empty())
            {
                output += "0\n";
                continue;
            }

            for (size_t i = 0; i < value.size(); ++i)
            {
                if (std::cmp_not_equal(i, 0))
                    output += ", ";

                output += std::to_string(
                    static_cast<unsigned char>(value[i])
                );
            }

            output += ", 0\n";
        }

        output += "\n";
    }

    output += "section .text\n\n";

    for (const auto& function : program.functions)
    {
        generate_function(function, function.name);
        output += "\n";
    }
    for (const auto& name_space : program.namespaces)
    {
        for (const auto& function : name_space.functions)
        {
            generate_function(
                function,
                name_space.name + "." + function.name
            );
            output += "\n";
        }
    }
    for (const auto& definition : program.classes)
    {
        for (const auto& method : definition.methods)
        {
            generate_function(
                method,
                definition.name + "." + method.name,
                definition.name + "*"
            );
            output += "\n";
        }
    }
    for (const auto& name_space : program.namespaces)
    {
        for (const auto& definition : name_space.classes)
        {
            const std::string class_name =
                name_space.name + "." + definition.name;
            for (const auto& method : definition.methods)
            {
                generate_function(
                    method,
                    class_name + "." + method.name,
                    class_name + "*"
                );
                output += "\n";
            }
        }
    }

    output += "\nsection .note.GNU-stack noalloc noexec nowrite progbits\n";

    return output;
}
