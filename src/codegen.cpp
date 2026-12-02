#include "codegen.hpp"

#include <stdexcept>
#include <sstream>

std::string CodeGenerator::next_label()
{
    return ".L" + std::to_string(label_counter++);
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

            stack_size += 4;
            variable_offsets[statement.name] = -stack_size;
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
        case Expression::Integer:
        {
            output +=
                "    mov eax, " +
                std::to_string(expression.value) + "\n";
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

            output +=
                "    mov eax, dword [rbp" +
                std::to_string(it->second) + "]\n";

            break;
        }

        case Expression::Binary:
        {
            generate_expression(*expression.left);
            output += "    push rax\n";

            generate_expression(*expression.right);

            output +=
                "    mov r10d, eax\n"
                "    pop rax\n";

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
                output +=
                    "    cdq\n"
                    "    idiv r10d\n";
            }
            else
            {
                output += "    cmp eax, r10d\n";

                if (expression.op == "==")
                    output += "    sete al\n";
                else if (expression.op == "!=")
                    output += "    setne al\n";
                else if (expression.op == ">")
                    output += "    setg al\n";
                else if (expression.op == "<")
                    output += "    setl al\n";
                else if (expression.op == ">=")
                    output += "    setge al\n";
                else if (expression.op == "<=")
                    output += "    setle al\n";
                else
                    throw std::runtime_error(
                        "Unsupported binary operator: " + expression.op
                    );

                output += "    movzx eax, al\n";
            }

            break;
        }

        case Expression::Call:
        {
            generate_call(expression);
            break;
        }
    }
}

void CodeGenerator::generate_call(const Expression& expr)
{
    static const char* registers[] = {
        "rdi", "rsi", "rdx", "rcx", "r8", "r9"
    };

    static const char* registers32[] = {
        "edi", "esi", "edx", "ecx", "r8d", "r9d"
    };

    if (expr.arguments.size() > 6)
        throw std::runtime_error("Maximum of 6 arguments supported");

    for (size_t i = 0; i < expr.arguments.size(); ++i)
    {
        const Expression& argument = *expr.arguments[i];

        generate_expression(argument);

        if (argument.type == Expression::String)
        {
            output += "    mov " +
                std::string(registers[i]) + ", rax\n";
        }
        else
        {
            output += "    mov " +
                std::string(registers32[i]) + ", eax\n";
        }
    }

    output += "    call " + expr.name;

    if (external_functions.count(expr.name))
        output += " wrt ..plt";

    output += "\n";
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
            generate_expression(*statement.expression);

            auto it = variable_offsets.find(statement.name);

            if (it == variable_offsets.end())
                throw std::runtime_error(
                    "Unknown variable: " + statement.name
                );

            output +=
                "    mov dword [rbp" +
                std::to_string(it->second) + "], eax\n";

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
    }
}

void CodeGenerator::generate_statements(
    const std::vector<Statement>& statements
)
{
    for (const auto& statement : statements)
        generate_statement(statement);
}

void CodeGenerator::generate_function(const Function& function)
{
    variable_offsets.clear();
    loop_labels.clear();
    stack_size = 0;

    // Allocate stack slots for parameters first.
    for (const auto& parameter : function.parameter_names)
    {
        stack_size += 4;
        variable_offsets[parameter] = -stack_size;
    }

    // Allocate stack slots for local variables.
    collect_variables(function.body);

    int aligned_stack_size =
        ((stack_size + 15) / 16) * 16;

    output +=
        "global " + function.name + "\n"
        + function.name + ":\n"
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

    // Save incoming parameters to their stack slots.
    for (size_t i = 0; i < function.parameter_names.size(); ++i)
    {
        int offset = variable_offsets.at(
            function.parameter_names[i]
        );

        output +=
            "    mov dword [rbp" +
            std::to_string(offset) + "], " +
            parameter_registers[i] + "\n";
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

    for (const auto& external : program.externals)
    {
        external_functions[external.name] = true;
    }
    output.clear();
    label_counter = 0;

    collect_strings(program);

    // External symbols.
    for (const auto& external : program.externals)
    {
        output += "extern " + external.name + "\n";
    }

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
                if (i != 0)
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
        generate_function(function);
        output += "\n";
    }

    output += "\nsection .note.GNU-stack noalloc noexec nowrite progbits\n";

    return output;
}
