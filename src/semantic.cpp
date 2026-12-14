#include "semantic.hpp"

#include <algorithm>
#include <cctype>

const std::string& SemanticAnalyzer::error() const
{
    return error_message;
}

bool SemanticAnalyzer::analyze(const Program& program)
{
    error_message.clear();
    externals.clear();
    typedefs.clear();
    structs.clear();
    classes.clear();
    user_functions.clear();
    user_function_parameters.clear();
    variable_types.clear();

    auto add_struct = [this](const StructDefinition& definition,
                             const std::string& name) {
        if (structs.count(name) || classes.count(name) ||
            typedefs.count(name) ||
            name == "int" || name == "unsigned int" ||
            name == "char" || name == "str")
        {
            error_message = "Duplicate type: " + name;
            return false;
        }
        StructDefinition scoped = definition;
        scoped.name = name;
        structs.emplace(name, std::move(scoped));
        return true;
    };

    for (const auto& definition : program.structs)
    {
        if (!add_struct(definition, definition.name))
            return false;
    }

    for (const auto& definition : program.classes)
    {
        if (structs.count(definition.name) || typedefs.count(definition.name) ||
            classes.count(definition.name) || definition.name == "int" ||
            definition.name == "unsigned int" ||
            definition.name == "char" || definition.name == "str")
        {
            error_message = "Duplicate type: " + definition.name;
            return false;
        }
        classes.emplace(definition.name, &definition);
    }

    for (const auto& name_space : program.namespaces)
    {
        for (const auto& definition : name_space.structs)
            if (!add_struct(definition,
                            name_space.name + "." + definition.name))
                return false;
        for (const auto& definition : name_space.classes)
        {
            const std::string name =
                name_space.name + "." + definition.name;
            if (structs.count(name) || typedefs.count(name) ||
                classes.count(name) || name == "int" ||
                name == "unsigned int" || name == "char" || name == "str")
            {
                error_message = "Duplicate type: " + name;
                return false;
            }
            classes.emplace(name, &definition);
        }
    }

    auto add_typedef = [this](const Typedef& definition,
                              const std::string& name) {
        if (typedefs.count(name) || structs.count(name) ||
            classes.count(name) ||
            name == "int" || name == "unsigned int" ||
            name == "char" || name == "str")
        {
            error_message = "Duplicate type: " + name;
            return false;
        }
        typedefs.emplace(name, definition.target_type);
        return true;
    };
    for (const auto& definition : program.typedefs)
    {
        if (!add_typedef(definition, definition.name))
            return false;
    }
    for (const auto& name_space : program.namespaces)
    {
        for (const auto& definition : name_space.typedefs)
            if (!add_typedef(
                    definition,
                    name_space.name + "." + definition.name
                ))
                return false;
    }

    for (const auto& [name, target] : typedefs)
    {
        if (!is_known_type(target) || resolve_type(name).empty())
        {
            error_message = "Invalid typedef: " + name;
            return false;
        }
    }

    for (const auto& [name, definition] : structs)
    {
        std::unordered_map<std::string, bool> field_names;
        for (const auto& field : definition.fields)
        {
            if (field_names.count(field.name))
            {
                error_message =
                    "Duplicate field " + field.name + " in struct " + name;
                return false;
            }
            field_names[field.name] = true;
            if (!is_known_type(field.type))
            {
                error_message =
                    "Unknown field type " + field.type + " in struct " + name;
                return false;
            }
            if (is_struct_type(field.type) || is_class_type(field.type))
            {
                error_message =
                    "Struct fields cannot contain objects by value: " + name;
                return false;
            }
        }
    }
    for (const auto& [name, class_definition] : classes)
    {
        std::unordered_map<std::string, bool> member_names;
        for (const auto& field : class_definition->fields)
        {
            if (member_names.count(field.name))
            {
                error_message =
                    "Duplicate member " + field.name + " in class " + name;
                return false;
            }
            member_names[field.name] = true;
            if (!is_known_type(field.type))
            {
                error_message =
                    "Unknown field type " + field.type + " in class " + name;
                return false;
            }
            if (is_struct_type(field.type) || is_class_type(field.type))
            {
                error_message =
                    "Class fields cannot contain objects by value: " + name;
                return false;
            }
        }
        for (const auto& method : class_definition->methods)
        {
            if (member_names.count(method.name))
            {
                error_message =
                    "Duplicate member " + method.name + " in class " + name;
                return false;
            }
            member_names[method.name] = true;
        }
    }

    auto add_external = [this](const ExternalFunction& definition,
                               const std::string& name) {
        ExternalFunction external = definition;
        external.name = name;
        if (externals.count(external.name))
        {
            error_message =
                "Duplicate external function: " + external.name;
            return false;
        }

        if (external.parameter_types.size() !=
            external.parameter_names.size())
        {
            error_message =
                "Invalid parameter declaration in: " + external.name;
            return false;
        }
        if (!is_known_type(external.return_type))
        {
            error_message = "Unknown return type in: " + external.name;
            return false;
        }
        if (is_class_type(external.return_type))
        {
            error_message = "Invalid return type in: " + external.name;
            return false;
        }
        for (const auto& type : external.parameter_types)
        {
            if (!is_known_type(type) || is_struct_type(type) ||
                is_class_type(type))
            {
                error_message =
                    "Invalid parameter type in: " + external.name;
                return false;
            }
        }

        externals.emplace(external.name, std::move(external));
        return true;
    };
    for (const auto& external : program.externals)
        if (!add_external(external, external.name))
            return false;
    for (const auto& name_space : program.namespaces)
    {
        for (const auto& external : name_space.externals)
            if (!add_external(
                    external,
                    name_space.name + "." + external.name
                ))
                return false;
    }

    auto add_function = [this](const Function& function,
                               const std::string& name,
                               const std::string& self_type) {
        if (externals.count(name) || user_functions.count(name))
        {
            error_message = "Duplicate function: " + name;
            return false;
        }

        if (function.parameter_types.size() !=
            function.parameter_names.size())
        {
            error_message = "Invalid parameter declaration in: " + name;
            return false;
        }
        if (!is_known_type(function.return_type) ||
            is_struct_type(function.return_type) ||
            is_class_type(function.return_type))
        {
            error_message = "Invalid return type in: " + name;
            return false;
        }
        for (const auto& type : function.parameter_types)
        {
            if (!is_known_type(type) || is_struct_type(type) ||
                is_class_type(type))
            {
                error_message = "Invalid parameter type in: " + name;
                return false;
            }
        }

        if (function.parameter_types.size() + (self_type.empty() ? 0 : 1) > 6)
        {
            error_message = "Maximum of 6 parameters supported in: " + name;
            return false;
        }

        user_functions.emplace(name, resolve_type(function.return_type));
        std::vector<std::string> types;
        if (!self_type.empty())
            types.push_back(resolve_type(self_type));
        for (const auto& type : function.parameter_types)
            types.push_back(resolve_type(type));
        user_function_parameters.emplace(name, std::move(types));
        return true;
    };
    std::vector<std::pair<const Function*, std::string>> functions;
    std::unordered_map<std::string, std::string> function_self_types;
    for (const auto& function : program.functions)
        functions.emplace_back(&function, function.name);
    for (const auto& name_space : program.namespaces)
        for (const auto& function : name_space.functions)
            functions.emplace_back(
                &function,
                name_space.name + "." + function.name
            );

    for (const auto& [function, name] : functions)
        if (!add_function(*function, name, ""))
            return false;
    auto register_class_methods = [&](const ClassDefinition& definition,
                                      const std::string& class_name) {
        for (const auto& method : definition.methods)
        {
            const std::string name = class_name + "." + method.name;
            if (!add_function(method, name, class_name + "*"))
                return false;
            functions.emplace_back(&method, name);
            function_self_types.emplace(name, class_name + "*");
        }
        return true;
    };
    for (const auto& definition : program.classes)
        if (!register_class_methods(definition, definition.name))
            return false;
    for (const auto& name_space : program.namespaces)
        for (const auto& definition : name_space.classes)
            if (!register_class_methods(
                    definition,
                    name_space.name + "." + definition.name
                ))
                return false;

    for (const auto& [function, name] : functions)
        if (!analyze_function(
                *function,
                name,
                function_self_types.count(name)
                    ? function_self_types.at(name)
                    : ""
            ))
            return false;

    return true;
}

bool SemanticAnalyzer::analyze_function(
    const Function& function,
    const std::string& name,
    const std::string& self_type
)
{
    variable_offsets.clear();
    variable_types.clear();
    current_return_type = function.return_type;
    current_function_name = name;

    if (!self_type.empty())
    {
        variable_offsets["self"] = 1;
        variable_types["self"] = resolve_type(self_type);
    }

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
        variable_types[name] = resolve_type(function.parameter_types[i]);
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

                if (!is_known_type(statement.declared_type))
                {
                    error_message = "Unknown type: " + statement.declared_type;
                    return false;
                }

                if (statement.expression &&
                    !analyze_expression(*statement.expression))
                    return false;

                if (statement.expression &&
                    !types_compatible(
                        statement.declared_type,
                        expression_type(*statement.expression)))
                {
                    error_message =
                        "Cannot initialize " + statement.declared_type +
                        " variable " + statement.name + " with " +
                        expression_type(*statement.expression);
                    return false;
                }
                if (statement.expression &&
                    is_struct_type(statement.declared_type))
                {
                    error_message =
                        "Struct variables cannot be initialized by value";
                    return false;
                }
                if (statement.expression &&
                    is_class_type(statement.declared_type))
                {
                    error_message =
                        "Class objects cannot be initialized by value";
                    return false;
                }
                if (!statement.constructor_arguments.empty() &&
                    !is_class_type(statement.declared_type))
                {
                    error_message =
                        "Constructor arguments require a class variable";
                    return false;
                }
                if (is_class_type(statement.declared_type))
                {
                    const std::string class_name =
                        resolve_type(statement.declared_type);
                    const std::string constructor = class_name + ".init";
                    auto constructor_parameters =
                        user_function_parameters.find(constructor);
                    if (constructor_parameters == user_function_parameters.end())
                    {
                        if (!statement.constructor_arguments.empty())
                        {
                            error_message =
                                "Class has no constructor: " + class_name;
                            return false;
                        }
                    }
                    else
                    {
                        const auto& parameter_types =
                            constructor_parameters->second;
                        if (statement.constructor_arguments.size() + 1 !=
                            parameter_types.size())
                        {
                            error_message =
                                "Incorrect constructor argument count for: " +
                                class_name;
                            return false;
                        }
                        for (size_t i = 0;
                             i < statement.constructor_arguments.size();
                             ++i)
                        {
                            const Expression& argument =
                                *statement.constructor_arguments[i];
                            if (!analyze_expression(argument))
                                return false;
                            if (!types_compatible(
                                    parameter_types[i + 1],
                                    expression_type(argument)
                                ))
                            {
                                error_message =
                                    "Constructor argument " +
                                    std::to_string(i + 1) + " of " +
                                    class_name + " must be " +
                                    parameter_types[i + 1];
                                return false;
                            }
                        }
                    }
                }
                if (!statement.expression &&
                    !is_struct_type(statement.declared_type) &&
                    !is_class_type(statement.declared_type) &&
                    !is_pointer_type(statement.declared_type))
                {
                    error_message =
                        "Only struct or class variables may be declared without an initializer";
                    return false;
                }

                variable_offsets[statement.name] =
                    static_cast<int>(variable_offsets.size()) + 1;
                variable_types[statement.name] =
                    resolve_type(statement.declared_type);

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
                         statement.target->type != Expression::Index &&
                         statement.target->type != Expression::Member)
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
                if (is_struct_type(expression_type(*statement.target)) ||
                    is_struct_type(expression_type(*statement.expression)) ||
                    is_class_type(expression_type(*statement.target)) ||
                    is_class_type(expression_type(*statement.expression)))
                {
                    error_message =
                        "Struct values cannot be copied by value";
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

            case Statement::C11:
            {
                if (statement.c.empty())
                {
                    error_message = "C block cannot be empty";
                    return false;
                }
                break;
            }

            case Statement::Assembly:
            {
                size_t position = 0;
                while ((position = statement.assembly.find("$(", position)) !=
                       std::string::npos)
                {
                    const size_t end =
                        statement.assembly.find(')', position + 2);
                    if (end == std::string::npos)
                    {
                        error_message =
                            "Unterminated assembly variable reference";
                        return false;
                    }

                    const std::string name = statement.assembly.substr(
                        position + 2,
                        end - position - 2
                    );
                    const bool valid_name =
                        !name.empty() &&
                        (std::isalpha(
                             static_cast<unsigned char>(name.front())
                         ) || name.front() == '_') &&
                        std::all_of(
                            name.begin() + 1,
                            name.end(),
                            [](unsigned char character)
                            {
                                return std::isalnum(character) ||
                                       character == '_';
                            }
                        );

                    if (!valid_name)
                    {
                        error_message =
                            "Invalid assembly variable reference";
                        return false;
                    }
                    if (!variable_offsets.count(name))
                    {
                        error_message =
                            "Unknown variable in assembly: " + name;
                        return false;
                    }

                    position = end + 1;
                }
                break;
            }

            case Statement::Label:
            {
                // Labels are valid; no semantic checks needed
                break;
            }

            case Statement::Goto:
            {
                // Goto statements are valid; no semantic checks needed
                // Note: We could add label existence validation here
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

        case Expression::ArrayLiteral:
        {
            if (expression.arguments.empty())
            {
                error_message = "Cannot infer element type of an empty array";
                return false;
            }

            std::string element_type;
            for (const auto& element : expression.arguments)
            {
                if (!analyze_expression(*element))
                    return false;
                const std::string type = expression_type(*element);
                if (element_type.empty())
                    element_type = type;
                else if (!types_compatible(element_type, type))
                {
                    error_message = "Incompatible array element types";
                    return false;
                }
            }
            return true;
        }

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
                expression.left->type != Expression::Index &&
                expression.left->type != Expression::Member)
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

        case Expression::Member:
        {
            if (!analyze_expression(*expression.left))
                return false;
            std::string type = resolve_type(
                expression_type(*expression.left)
            );
            const size_t pointer = type.find_first_of('*');
            if (pointer != std::string::npos)
                type = type.substr(0, pointer);
            auto structure = structs.find(type);
            const auto class_definition = classes.find(type);
            if (structure == structs.end() &&
                class_definition == classes.end())
            {
                error_message = "Cannot access member of non-object type " + type;
                return false;
            }
            const auto& fields = structure != structs.end()
                ? structure->second.fields
                : class_definition->second->fields;
            for (const auto& field : fields)
            {
                if (field.name == expression.name)
                    return true;
            }
            error_message =
                "Unknown field " + expression.name + " in type " + type;
            return false;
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
    const std::string call_name = method_name(expression);
    const bool is_method_call = call_name != expression.name;

    // Check external functions first.
    auto external = externals.find(call_name);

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
            const bool null_pointer =
                is_pointer_type(function.parameter_types[i]) &&
                argument.type == Expression::Integer &&
                argument.value == 0;

            if (!null_pointer &&
                !types_compatible(function.parameter_types[i], actual_type))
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

    auto user_function = user_functions.find(call_name);

    if (user_function != user_functions.end())
    {
        const auto& parameter_types =
            user_function_parameters.at(call_name);
        const size_t first_argument = is_method_call ? 1 : 0;

        if (expression.arguments.size() + first_argument !=
            parameter_types.size())
        {
            error_message =
                "Incorrect argument count for: " + call_name;
            return false;
        }

        for (size_t i = 0; i < expression.arguments.size(); ++i)
        {
            const Expression& argument = *expression.arguments[i];

            if (!analyze_expression(argument))
                return false;

            const std::string actual_type = expression_type(argument);
            if (!types_compatible(
                    parameter_types[i + first_argument],
                    actual_type
                ))
            {
                error_message =
                    "Argument " + std::to_string(i + 1) +
                    " of " + call_name + " must be " +
                    parameter_types[i + first_argument];
                return false;
            }
        }

        return true;
    }

    error_message =
    "Unknown function: " + call_name;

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
        case Expression::ArrayLiteral:
        {
            if (expression.arguments.empty())
                return "";
            return expression_type(*expression.arguments.front()) + "[]";
        }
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
        case Expression::Member:
        {
            std::string type = resolve_type(
                expression_type(*expression.left)
            );
            const size_t pointer = type.find_first_of('*');
            if (pointer != std::string::npos)
                type = type.substr(0, pointer);
            auto structure = structs.find(type);
            if (structure != structs.end())
            {
                for (const auto& field : structure->second.fields)
                {
                    if (field.name == expression.name)
                        return resolve_type(field.type);
                }
            }
            auto class_definition = classes.find(type);
            if (class_definition != classes.end())
            {
                for (const auto& field : class_definition->second->fields)
                {
                    if (field.name == expression.name)
                        return resolve_type(field.type);
                }
            }
            return "";
        }
        case Expression::Call:
        {
            const std::string call_name = method_name(expression);
            auto external = externals.find(call_name);
            if (external != externals.end())
                return external->second.return_type;
            auto function = user_functions.find(call_name);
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
    const std::string resolved_expected = resolve_type(expected);
    const std::string resolved_actual = resolve_type(actual);
    if (resolved_expected == resolved_actual)
        return true;

    const size_t expected_array = resolved_expected.find('[');
    const size_t actual_array = resolved_actual.find('[');
    if (expected_array != std::string::npos ||
        actual_array != std::string::npos)
    {
        const std::string expected_element =
            expected_array == std::string::npos
                ? resolved_expected
                : resolved_expected.substr(0, expected_array);
        const std::string actual_element =
            actual_array == std::string::npos
                ? resolved_actual
                : resolved_actual.substr(0, actual_array);
        if (types_compatible(expected_element, actual_element))
            return true;
    }

    const bool expected_char_pointer =
        resolved_expected == "str" || resolved_expected == "char[]" ||
        resolved_expected == "char*";
    const bool actual_char_pointer =
        resolved_actual == "str" || resolved_actual == "char[]" ||
        resolved_actual == "char*";
    if (expected_char_pointer && actual_char_pointer)
        return true;

    const bool expected_integer =
        resolved_expected == "int" || resolved_expected == "unsigned int" ||
        resolved_expected == "char";
    const bool actual_integer =
        resolved_actual == "int" || resolved_actual == "unsigned int" ||
        resolved_actual == "char";
    return expected_integer && actual_integer;
}

bool SemanticAnalyzer::is_pointer_type(const std::string& type) const
{
    const std::string resolved = resolve_type(type);
    return (!resolved.empty() && resolved.back() == '*') ||
        resolved == "char[]" || resolved == "str" ||
        resolved.find('[') != std::string::npos;
}

std::string SemanticAnalyzer::resolve_type(const std::string& type) const
{
    if (type == "char[]" || type == "str")
        return type;
    const size_t pointer_start = type.find_first_of('*');
    const std::string base = type.substr(0, pointer_start);
    std::string suffix = pointer_start == std::string::npos
        ? ""
        : type.substr(pointer_start);
    std::string resolved = base;
    std::unordered_map<std::string, bool> seen;
    while (typedefs.count(resolved))
    {
        if (seen.count(resolved))
            return "";
        seen[resolved] = true;
        const std::string& target = typedefs.at(resolved);
        const size_t target_pointer = target.find_first_of('*');
        resolved = target.substr(0, target_pointer);
        if (target == "char[]" || target == "str")
            return target + suffix;
        if (target_pointer != std::string::npos)
            suffix.insert(0, target.substr(target_pointer));
    }
    return resolved + suffix;
}

bool SemanticAnalyzer::is_known_type(const std::string& type) const
{
    if (type == "char[]" || type == "str")
        return true;
    const size_t array = type.find('[');
    if (array != std::string::npos)
    {
        const std::string element = type.substr(0, array);
        return is_known_type(element);
    }
    const std::string resolved = resolve_type(type);
    if (resolved.empty())
        return false;
    size_t end = resolved.find_first_of('*');
    const std::string base = resolved.substr(0, end);
    return base == "int" || base == "unsigned int" || base == "char" ||
        structs.count(base) != 0 || classes.count(base) != 0;
}

bool SemanticAnalyzer::is_struct_type(const std::string& type) const
{
    return structs.count(resolve_type(type)) != 0;
}

bool SemanticAnalyzer::is_class_type(const std::string& type) const
{
    return classes.count(resolve_type(type)) != 0;
}

std::string SemanticAnalyzer::method_name(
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