#pragma once

#include "ast.hpp"

#include <string>
#include <unordered_map>

class SemanticAnalyzer
{
public:
    bool analyze(const Program& program);

    const std::string& error() const;

private:
    std::string error_message;
    std::string current_return_type;
    std::string current_function_name;

    std::unordered_map<std::string, ExternalFunction> externals;
    std::unordered_map<std::string, std::string> typedefs;
    std::unordered_map<std::string, StructDefinition> structs;
    std::unordered_map<std::string, const ClassDefinition*> classes;
    std::unordered_map<std::string, std::string> user_functions;
    std::unordered_map<std::string, int> variable_offsets;
    std::unordered_map<std::string, std::string> variable_types;
    std::unordered_map<std::string, std::vector<std::string>>
    user_function_parameters;

    bool analyze_function(
        const Function& function,
        const std::string& name,
        const std::string& self_type
    );

    bool analyze_statements(
        const std::vector<Statement>& statements,
        int loop_depth
    );

    bool analyze_expression(const Expression& expression);

    bool analyze_call(const Expression& expression);
    std::string expression_type(const Expression& expression) const;
    bool types_compatible(
        const std::string& expected,
        const std::string& actual
    ) const;
    bool is_pointer_type(const std::string& type) const;
    std::string resolve_type(const std::string& type) const;
    bool is_known_type(const std::string& type) const;
    bool is_struct_type(const std::string& type) const;
    bool is_class_type(const std::string& type) const;
    std::string method_name(const Expression& expression) const;
};