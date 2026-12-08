#pragma once

#include "lexer.hpp"
#include "ast.hpp"

class Parser
{
public:
    explicit Parser(const std::vector<Token>& tokens);

    Program parse();

private:
    const std::vector<Token>& tokens;
    size_t position = 0;

    const Token& current() const;
    const Token& advance();
    bool match(TokenType type);
    void expect(TokenType type);
    std::string parse_import();
    std::string parse_type();
    Typedef parse_typedef();
    StructDefinition parse_struct();
    ClassDefinition parse_class();
    NamespaceDefinition parse_namespace();

    ExternalFunction parse_external();
    Function parse_function();
    std::vector<Statement> parse_block();
    Statement parse_statement();
    Statement parse_assembly();
    Statement parse_ansic();
    Statement parse_if();
    Statement parse_while();

    std::unique_ptr<Expression> parse_expression();
    std::unique_ptr<Expression> parse_comparison();
    std::unique_ptr<Expression> parse_postfix();
    std::unique_ptr<Expression> parse_primary();
    std::unique_ptr<Expression> parse_call();
    std::vector<std::unique_ptr<Expression>> parse_arguments();
    std::unique_ptr<Expression> parse_additive();
    std::unique_ptr<Expression> parse_multiplicative();
    std::unique_ptr<Expression> parse_power();
    std::unique_ptr<Expression> parse_unary();
};
