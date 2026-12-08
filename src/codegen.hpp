#pragma once

#include "ast.hpp"

#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

class CodeGenerator
{
public:
    std::string generate(const Program& program);
    const std::vector<std::pair<std::string, std::string>>&
    inline_c_blocks() const;

private:
    std::string output;

    int label_counter = 0;
    int string_counter = 0;
    int c_counter = 0;
    int stack_size = 0;
    int temporary_stack_depth = 0;
    std::vector<std::pair<std::string, std::string>> c_blocks;

    std::unordered_map<std::string, int> variable_offsets;
    std::unordered_map<std::string, std::string> variable_types;
    std::unordered_map<std::string, std::string> string_labels;
    std::unordered_map<std::string, bool> external_functions;
    std::unordered_map<std::string, std::string> external_symbols;
    std::unordered_map<std::string, std::string> function_return_types;
    std::unordered_map<std::string, std::string> typedefs;
    std::unordered_map<std::string, StructDefinition> structs;
    std::unordered_map<std::string, const ClassDefinition*> classes;
    std::vector<std::pair<std::string, std::string>> loop_labels;

    void generate_function(
        const Function& function,
        const std::string& name,
        const std::string& self_type = ""
    );
    void generate_statements(const std::vector<Statement>& statements);
    void generate_statement(const Statement& statement);
    void generate_expression(const Expression& expression);
    std::string substitute_assembly_variables(
        const std::string& assembly
    ) const;
    void generate_index_address(const Expression& expression);
    void generate_member_address(const Expression& expression);
    void generate_call(const Expression& expression);
    void generate_call_to(
        const std::string& name,
        const std::vector<std::unique_ptr<Expression>>& arguments,
        const std::string& receiver
    );
    std::string method_name(const Expression& expression) const;
    bool is_pointer_expression(const Expression& expression) const;
    bool is_pointer_type(const std::string& type) const;
    std::string expression_type(const Expression& expression) const;
    std::string resolve_type(const std::string& type) const;
    bool is_struct_type(const std::string& type) const;

    void collect_variables(const std::vector<Statement>& statements);
    void collect_inline_c_statements(
        const std::vector<Statement>& statements
    );
    void collect_strings(const Program& program);
    void collect_string_expression(const Expression& expression);
    void collect_string_statements(const std::vector<Statement>& statements);

    std::string next_label();
    std::string get_string_label(const std::string& value);
    std::string function_symbol(const std::string& name) const;
};
