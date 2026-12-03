#include "semantic.hpp"

const std::string& SemanticAnalyzer::error() const
{
    return error_message;
}

bool SemanticAnalyzer::analyze(const Program& program)
{
    error_message.clear();
    externals.clear();
    user_functions.clear();
    user_function_parameters.clear();
    variable_types.clear();

    for (const auto& external : program.externals)
    {
        if (externals.count(external.name))
        {
            error_message = "Duplicate external function: " + external.name;
            return false;
        }

        if (external.parameter_types.size() !=
            external.parameter_names.size())
        {
            error_message =
                "Invalid parameter declaration in: " + external.name;
            return false;
        }

        externals.emplace(external.name, external);
    }

    for (const auto& function : program.functions)
    {
        if (externals.count(function.name) ||
            user_functions.count(function.name))
        {
            error_message = "Duplicate function: " + function.name;
            return false;
        }

        if (function.parameter_types.size() !=
            function.parameter_names.size())
        {
            error_message =
                "Invalid parameter declaration in: " + function.name;
            return false;
        }

        if (function.parameter_types.size() > 6)
        {
            error_message =
                "Maximum of 6 parameters supported in: " + function.name;
            return false;
        }

        user_functions.emplace(function.name, function.return_type);
        user_function_parameters.emplace(
            function.name,
            function.parameter_types
        );
    }

    for (const auto& function : program.functions)
    {
        if (!analyze_function(function))
            return false;
    }

    return true;
}

bool SemanticAnalyzer::analyze_function(const Function& function)
{
    variable_offsets.clear();
    variable_types.clear();
    current_return_type = function.return_type;
    current_function_name = function.name;

    for (size_t i = 0; i < function.parameter_names.size(); ++i)
    {
        const std::string& name = function.parameter_names[i];

        if (variable_offsets.count(name))
        {
            error_message = "Duplicate parameter: " + name;
            return false;
        }

        variable_offsets[name] =
            static_cast<int>(variable_offsets.size()) + 1;
        variable_types[name] = function.parameter_types[i];
    }

    return analyze_statements(function.body, 0);
}

bool SemanticAnalyzer::analyze_statements(
    const std::vector<Statement>& statements,
    int loop_depth
)
{
    for (const auto& statement : statements)
    {
        switch (statement.type)
        {
            case Statement::VariableDeclaration:
            {
                if (variable_offsets.count(statement.name))
                {
                    error_message =
                        "Duplicate variable: " + statement.name;

                    return false;
                }

                if (!analyze_expression(*statement.expression))
                    return false;

                if (!types_compatible(
                        statement.declared_type,
                        expression_type(*statement.expression)))
                {
                    error_message =
                        "Cannot initialize " + statement.declared_type +
                        " variable " + statement.name + " with " +
                        expression_type(*statement.expression);
                    return false;
                }

                variable_offsets[statement.name] =
                    static_cast<int>(variable_offsets.size()) + 1;
                variable_types[statement.name] = statement.declared_type;

                break;
            }

            case Statement::Assignment:
            {
                if (!statement.target)
                {
                    error_message = "Invalid assignment target";
                    return false;
                }

                if (statement.target->type == Expression::Variable)
                {
                    if (!variable_offsets.count(statement.target->name))
                    {
                        error_message =
                            "Unknown variable: " + statement.target->name;
                        return false;
                    }
                }
                else if (statement.target->type != Expression::Dereference &&
                         statement.target->type != Expression::Index)
                {
                    error_message = "Invalid assignment target";
                    return false;
                }

                if (!analyze_expression(*statement.target))
                    return false;
                if (!analyze_expression(*statement.expression))
                    return false;

                if (!types_compatible(
                        expression_type(*statement.target),
                        expression_type(*statement.expression)))
                {
                    error_message =
                        "Cannot assign " +
                        expression_type(*statement.expression) +
                        " to " + expression_type(*statement.target);
                    return false;
                }

                break;
            }

            case Statement::Return:
            {
                if (!analyze_expression(*statement.expression))
                    return false;

                if (!types_compatible(
                        current_return_type,
                        expression_type(*statement.expression)))
                {
                    error_message =
                        "Return type of " + current_function_name +
                        " must be " + current_return_type;
                    return false;
                }

                break;
            }

            case Statement::ExpressionStatement:
            {
                if (!analyze_expression(*statement.expression))
                    return false;

                break;
            }

            case Statement::If:
            {
                if (!analyze_expression(*statement.condition))
                    return false;

                if (!analyze_statements(statement.body, loop_depth))
                    return false;

                if (!analyze_statements(statement.else_body, loop_depth))
                    return false;

                break;
            }

            case Statement::While:
            {
                if (!analyze_expression(*statement.condition))
                    return false;

                if (!analyze_statements(statement.body, loop_depth + 1))
                    return false;

                break;
            }

            case Statement::Break:
            case Statement::Continue:
            {
                if (loop_depth == 0)
                {
                    error_message =
                        statement.type == Statement::Break
                            ? "'break' outside loop"
                            : "'continue' outside loop";
                    return false;
                }

                break;
            }
        }
    }

    return true;
}

bool SemanticAnalyzer::analyze_expression(
    const Expression& expression
)
{
    switch (expression.type)
    {
        case Expression::Integer:
        case Expression::Character:
        case Expression::String:
            return true;

        case Expression::PostIncrement:
        case Expression::PostDecrement:
        {
            if (expression.left->type != Expression::Variable)
            {
                error_message = "Postfix operator requires a variable";
                return false;
            }

            if (!analyze_expression(*expression.left))
                return false;

            const std::string type = expression_type(*expression.left);
            if (type != "int" && type != "char" &&
                !is_pointer_type(type))
            {
                error_message =
                    "Postfix operator requires an integer or pointer";
                return false;
            }

            return true;
        }

        case Expression::Variable:
        {
            if (!variable_offsets.count(expression.name))
            {
                error_message =
                    "Unknown variable: " + expression.name;

                return false;
            }

            return true;
        }

        case Expression::Binary:
        {
            if (!analyze_expression(*expression.left))
                return false;

            if (!analyze_expression(*expression.right))
                return false;

            const std::string left_type = expression_type(*expression.left);
            const std::string right_type = expression_type(*expression.right);
            if (is_pointer_type(left_type) || is_pointer_type(right_type))
            {
                const bool comparison =
                    expression.op == "==" || expression.op == "!=" ||
                    expression.op == ">" || expression.op == "<" ||
                    expression.op == ">=" || expression.op == "<=";
                if (!comparison)
                {
                    error_message = "Pointer arithmetic is not supported";
                    return false;
                }

                if (!is_pointer_type(left_type) ||
                    !is_pointer_type(right_type) ||
                    !types_compatible(left_type, right_type))
                {
                    error_message =
                        "Cannot compare incompatible pointer types";
                    return false;
                }
            }

            return true;
        }

        case Expression::AddressOf:
        {
            if (expression.left->type != Expression::Variable &&
                expression.left->type != Expression::Dereference &&
                expression.left->type != Expression::Index)
            {
                error_message = "Address-of requires an lvalue";
                return false;
            }
            return analyze_expression(*expression.left);
        }

        case Expression::Dereference:
        {
            if (!analyze_expression(*expression.left))
                return false;

            const std::string type = expression_type(*expression.left);
            if (type.empty() ||
                (type.back() != '*' && type != "char[]" && type != "str"))
            {
                error_message = "Cannot dereference non-pointer type " + type;
                return false;
            }
            return true;
        }

        case Expression::Index:
        {
            if (!analyze_expression(*expression.left) ||
                !analyze_expression(*expression.right))
                return false;

            const std::string base_type = expression_type(*expression.left);
            const std::string index_type = expression_type(*expression.right);
            if (!is_pointer_type(base_type))
            {
                error_message = "Cannot index non-pointer type " + base_type;
                return false;
            }
            if (index_type != "int" && index_type != "char")
            {
                error_message = "Array index must be an integer";
                return false;
            }
            return true;
        }

        case Expression::Call:
            return analyze_call(expression);
    }

    return false;
}

bool SemanticAnalyzer::analyze_call(
    const Expression& expression
)
{
    // Check external functions first.
    auto external = externals.find(expression.name);

    if (external != externals.end())
    {
        const ExternalFunction& function = external->second;

        if (expression.arguments.size() !=
            function.parameter_types.size())
        {
            error_message =
                "Incorrect argument count for: " + expression.name;

            return false;
        }

        for (size_t i = 0; i < expression.arguments.size(); ++i)
        {
            const Expression& argument = *expression.arguments[i];

            if (!analyze_expression(argument))
                return false;

            const std::string actual_type = expression_type(argument);

            if (!types_compatible(function.parameter_types[i], actual_type))
            {
                error_message =
                    "Argument " + std::to_string(i + 1) +
                    " of " + expression.name +
                    " must be " + function.parameter_types[i];

                return false;
            }
        }

        return true;
    }

    auto user_function = user_functions.find(expression.name);

    if (user_function != user_functions.end())
    {
        const auto& parameter_types =
            user_function_parameters.at(expression.name);

        if (expression.arguments.size() != parameter_types.size())
        {
            error_message =
                "Incorrect argument count for: " + expression.name;
            return false;
        }

        for (size_t i = 0; i < expression.arguments.size(); ++i)
        {
            const Expression& argument = *expression.arguments[i];

            if (!analyze_expression(argument))
                return false;

            const std::string actual_type = expression_type(argument);
            if (!types_compatible(parameter_types[i], actual_type))
            {
                error_message =
                    "Argument " + std::to_string(i + 1) +
                    " of " + expression.name + " must be " +
                    parameter_types[i];
                return false;
            }
        }

        return true;
    }

    error_message =
        "Unknown function: " + expression.name;

    return false;
}

std::string SemanticAnalyzer::expression_type(
    const Expression& expression
) const
{
    switch (expression.type)
    {
        case Expression::Integer:
            return "int";
        case Expression::Character:
            return "char";
        case Expression::String:
            return "char[]";
        case Expression::Variable:
        {
            auto variable = variable_types.find(expression.name);
            return variable == variable_types.end() ? "" : variable->second;
        }
        case Expression::Binary:
            return "int";
        case Expression::PostIncrement:
        case Expression::PostDecrement:
            return expression_type(*expression.left);
        case Expression::AddressOf:
            return expression_type(*expression.left) + "*";
        case Expression::Dereference:
        {
            const std::string type = expression_type(*expression.left);
            if (!type.empty() && type.back() == '*')
                return type.substr(0, type.size() - 1);
            if (type == "char[]" || type == "str")
                return "char";
            return "";
        }
        case Expression::Index:
        {
            const std::string type = expression_type(*expression.left);
            if (!type.empty() && type.back() == '*')
                return type.substr(0, type.size() - 1);
            if (type == "char[]" || type == "str")
                return "char";
            return "";
        }
        case Expression::Call:
        {
            auto external = externals.find(expression.name);
            if (external != externals.end())
                return external->second.return_type;
            auto function = user_functions.find(expression.name);
            return function == user_functions.end() ? "" : function->second;
        }
    }

    return "";
}

bool SemanticAnalyzer::types_compatible(
    const std::string& expected,
    const std::string& actual
) const
{
    if (expected == actual)
        return true;

    const bool expected_char_pointer =
        expected == "str" || expected == "char[]" || expected == "char*";
    const bool actual_char_pointer =
        actual == "str" || actual == "char[]" || actual == "char*";
    if (expected_char_pointer && actual_char_pointer)
        return true;

    return (expected == "int" || expected == "char") &&
        (actual == "int" || actual == "char");
}

bool SemanticAnalyzer::is_pointer_type(const std::string& type) const
{
    return (!type.empty() && type.back() == '*') ||
        type == "char[]" || type == "str";
}