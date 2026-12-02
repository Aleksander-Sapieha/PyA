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

        for (const auto& type : function.parameter_types)
        {
            if (type != "int")
            {
                error_message =
                    "User-defined functions currently only support int parameters";
                return false;
            }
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

                variable_offsets[statement.name] =
                    static_cast<int>(variable_offsets.size()) + 1;

                break;
            }

            case Statement::Assignment:
            {
                if (!variable_offsets.count(statement.name))
                {
                    error_message =
                        "Unknown variable: " + statement.name;

                    return false;
                }

                if (!analyze_expression(*statement.expression))
                    return false;

                break;
            }

            case Statement::Return:
            {
                if (!analyze_expression(*statement.expression))
                    return false;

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
        case Expression::String:
            return true;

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

            std::string actual_type;

            switch (argument.type)
            {
                case Expression::Integer:
                    actual_type = "int";
                    break;

                case Expression::String:
                    actual_type = "str";
                    break;

                default:
                    error_message =
                        "Unsupported argument type in call to: " +
                        expression.name;

                    return false;
            }

            if (actual_type != function.parameter_types[i])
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

            if (argument.type == Expression::String)
            {
                error_message =
                    "Argument " + std::to_string(i + 1) +
                    " of " + expression.name + " must be int";
                return false;
            }
        }

        return true;
    }

    error_message =
        "Unknown function: " + expression.name;

    return false;
}