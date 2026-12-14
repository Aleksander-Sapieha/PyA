
#include "parser.hpp"

#include <stdexcept>
#include <string>

Parser::Parser(const std::vector<Token>& tokens)
    : tokens(tokens)
{
}

const Token& Parser::current() const
{
    return tokens[position];
}

const Token& Parser::advance()
{
    return tokens[position++];
}

bool Parser::match(TokenType type)
{
    if (current().type != type)
        return false;

    advance();
    return true;
}

void Parser::expect(TokenType type)
{
    if (current().type != type)
    {
        throw std::runtime_error(
            "Expected token type " +
            std::to_string(static_cast<int>(type)) +
            ", got " +
            std::to_string(static_cast<int>(current().type)) +
            " at line " +
            std::to_string(current().line) +
            " (value: '" + current().value + "')"
        );
    }

    advance();
}

std::string Parser::parse_import()
{
    expect(TokenType::Import);

    std::string path;
    if (current().type == TokenType::String)
    {
        path = advance().value;
    }
    else if (current().type == TokenType::Identifier)
    {
        path = advance().value;
        while (match(TokenType::Dot))
        {
            if (current().type != TokenType::Identifier)
                throw std::runtime_error(
                    "Expected module name after '.'"
                );
            path += "." + advance().value;
        }
    }
    else
    {
        throw std::runtime_error(
            "Expected a file path or module name after import"
        );
    }

    expect(TokenType::Newline);
    return path;
}

std::string Parser::parse_type()
{
    std::string type;

    if (match(TokenType::Unsigned))
    {
        match(TokenType::Int);
        type = "unsigned int";
    }
    else if (match(TokenType::Int))
        type = "int";
    else if (match(TokenType::Str))
        type = "str";
    else if (match(TokenType::Char))
    {
        if (match(TokenType::LeftBracket))
        {
            if (match(TokenType::RightBracket))
                type = "char[]";
            else
            {
                if (current().type != TokenType::Integer)
                    throw std::runtime_error("Array size must be an integer");
                type = "char[" + advance().value + "]";
                expect(TokenType::RightBracket);
            }
        }
        else
            type = "char";
    }
    else if (current().type == TokenType::Identifier)
    {
        type = advance().value;
        while (match(TokenType::Dot))
        {
            if (current().type != TokenType::Identifier)
                throw std::runtime_error(
                    "Expected type name after '.'"
                );
            type += "." + advance().value;
        }
    }
    else
        throw std::runtime_error("Unsupported type");

    while (match(TokenType::LeftBracket))
    {
        if (match(TokenType::RightBracket))
            type += "[]";
        else
        {
            if (current().type != TokenType::Integer)
                throw std::runtime_error("Array size must be an integer");
            type += "[" + advance().value + "]";
            expect(TokenType::RightBracket);
        }
    }

    while (match(TokenType::Star))
        type += "*";
    while (match(TokenType::Power))
        type += "**";

    return type;
}

Typedef Parser::parse_typedef()
{
    expect(TokenType::Typedef);
    if (current().type != TokenType::Identifier)
        throw std::runtime_error("Expected typedef name");

    Typedef definition;
    definition.name = advance().value;
    expect(TokenType::Equal);
    definition.target_type = parse_type();
    expect(TokenType::Newline);
    return definition;
}

StructDefinition Parser::parse_struct()
{
    expect(TokenType::Struct);
    if (current().type != TokenType::Identifier)
        throw std::runtime_error("Expected struct name");

    StructDefinition definition;
    definition.name = advance().value;
    expect(TokenType::Colon);
    expect(TokenType::Newline);
    expect(TokenType::Indent);

    while (current().type != TokenType::Dedent &&
           current().type != TokenType::End)
    {
        if (match(TokenType::Newline))
            continue;
        if (match(TokenType::Pass))
        {
            expect(TokenType::Newline);
            continue;
        }
        if (current().type != TokenType::Identifier)
            throw std::runtime_error("Expected struct field name");

        StructField field;
        field.name = advance().value;
        expect(TokenType::Colon);
        field.type = parse_type();
        expect(TokenType::Newline);
        definition.fields.push_back(std::move(field));
    }

    expect(TokenType::Dedent);
    if (definition.fields.empty())
        throw std::runtime_error("Struct must contain at least one field");
    return definition;
}

ClassDefinition Parser::parse_class()
{
    expect(TokenType::Class);
    if (current().type != TokenType::Identifier)
        throw std::runtime_error("Expected class name");

    ClassDefinition definition;
    definition.name = advance().value;
    expect(TokenType::Colon);
    expect(TokenType::Newline);
    expect(TokenType::Indent);

    while (current().type != TokenType::Dedent &&
           current().type != TokenType::End)
    {
        if (match(TokenType::Newline))
            continue;
        if (match(TokenType::Pass))
        {
            expect(TokenType::Newline);
            continue;
        }
        if (current().type == TokenType::Def)
        {
            definition.methods.push_back(parse_function());
            continue;
        }
        if (current().type != TokenType::Identifier)
            throw std::runtime_error("Expected class field name");

        StructField field;
        field.name = advance().value;
        expect(TokenType::Colon);
        field.type = parse_type();
        expect(TokenType::Newline);
        definition.fields.push_back(std::move(field));
    }

    expect(TokenType::Dedent);
    return definition;
}

NamespaceDefinition Parser::parse_namespace()
{
    expect(TokenType::Namespace);
    if (current().type != TokenType::Identifier &&
        current().type != TokenType::Int)
        throw std::runtime_error("Expected namespace name");

    NamespaceDefinition definition;
    definition.name = advance().value;
    expect(TokenType::Colon);
    expect(TokenType::Newline);
    expect(TokenType::Indent);

    while (current().type != TokenType::Dedent &&
           current().type != TokenType::End)
    {
        if (match(TokenType::Newline))
            continue;
        if (match(TokenType::Pass))
        {
            expect(TokenType::Newline);
            continue;
        }
        if (current().type == TokenType::Typedef)
            definition.typedefs.push_back(parse_typedef());
        else if (current().type == TokenType::Struct)
            definition.structs.push_back(parse_struct());
        else if (current().type == TokenType::Class)
            definition.classes.push_back(parse_class());
        else if (current().type == TokenType::External)
            definition.externals.push_back(parse_external());
        else if (current().type == TokenType::Def)
            definition.functions.push_back(parse_function());
        else
            throw std::runtime_error(
                "Expected typedef, struct, class, external, or function "
                "in namespace " + definition.name
            );
    }

    expect(TokenType::Dedent);
    return definition;
}

Program Parser::parse()
{
    Program program;

    while (current().type != TokenType::End)
    {
        if (match(TokenType::Newline))
            continue;

        if (current().type == TokenType::Import)
        {
            program.imports.push_back(parse_import());
        }
        else if (current().type == TokenType::Typedef)
        {
            program.typedefs.push_back(parse_typedef());
        }
        else if (current().type == TokenType::Struct)
        {
            program.structs.push_back(parse_struct());
        }
        else if (current().type == TokenType::Class)
        {
            program.classes.push_back(parse_class());
        }
        else if (current().type == TokenType::Namespace)
        {
            program.namespaces.push_back(parse_namespace());
        }
        else if (current().type == TokenType::External)
        {
            program.externals.push_back(parse_external());
        }
        else
        {
            program.functions.push_back(parse_function());
        }
    }

    return program;
}

ExternalFunction Parser::parse_external()
{
    ExternalFunction external;

    expect(TokenType::External);

    external.return_type = parse_type();

    if (current().type != TokenType::Identifier)
        throw std::runtime_error("Expected external function name");

    external.name = advance().value;

    expect(TokenType::LeftParen);

    if (current().type != TokenType::RightParen)
    {
        while (true)
        {
            external.parameter_types.push_back(parse_type());

            if (current().type != TokenType::Identifier)
                throw std::runtime_error("Expected parameter name");

            external.parameter_names.push_back(advance().value);

            if (!match(TokenType::Comma))
                break;
        }
    }

    expect(TokenType::RightParen);
    expect(TokenType::Newline);

    return external;
}

Function Parser::parse_function()
{
    Function function;

    expect(TokenType::Def);

    if (current().type != TokenType::Identifier)
        throw std::runtime_error("Expected function name");

    function.name = advance().value;

    expect(TokenType::LeftParen);

    // Parse parameters.
    if (current().type != TokenType::RightParen)
    {
        while (true)
        {
            std::string parameter_type = parse_type();

            if (current().type != TokenType::Identifier)
                throw std::runtime_error("Expected parameter name");

            function.parameter_types.push_back(parameter_type);
            function.parameter_names.push_back(advance().value);

            if (!match(TokenType::Comma))
                break;
        }
    }

    expect(TokenType::RightParen);
    expect(TokenType::Arrow);

    function.return_type = parse_type();

    expect(TokenType::Colon);
    expect(TokenType::Newline);
    expect(TokenType::Indent);

    function.body = parse_block();

    return function;
}
std::vector<Statement> Parser::parse_block()
{
    std::vector<Statement> statements;

    while (current().type != TokenType::Dedent &&
           current().type != TokenType::End)
    {
        if (match(TokenType::Newline))
            continue;

        statements.push_back(parse_statement());
    }

    expect(TokenType::Dedent);

    return statements;
}

Statement Parser::parse_statement()
{
    if (current().type == TokenType::Asm)
        return parse_assembly();
    if (current().type == TokenType::C11)
        return parse_ansic();

    if (current().type == TokenType::Identifier)
    {
        if (current().value == "label")
        {
            advance();
            Statement statement;
            statement.type = Statement::Label;
            
            if (current().type != TokenType::Identifier)
                throw std::runtime_error("Expected label name");
            
            statement.name = advance().value;
            expect(TokenType::Colon);
            expect(TokenType::Newline);
            
            return statement;
        }

        if (current().value == "goto")
        {
            advance();
            Statement statement;
            statement.type = Statement::Goto;
            
            if (current().type != TokenType::Identifier)
                throw std::runtime_error("Expected label name after goto");
            
            statement.name = advance().value;
            expect(TokenType::Newline);
            
            return statement;
        }
    }

    bool identifier_type_declaration = false;
    if (current().type == TokenType::Identifier)
    {
        size_t lookahead = position + 1;
        while (lookahead + 1 < tokens.size() &&
               tokens[lookahead].type == TokenType::Dot &&
               tokens[lookahead + 1].type == TokenType::Identifier)
            lookahead += 2;
        while (lookahead < tokens.size() &&
               (tokens[lookahead].type == TokenType::Star ||
                tokens[lookahead].type == TokenType::Power))
            ++lookahead;
        identifier_type_declaration =
            lookahead < tokens.size() &&
            tokens[lookahead].type == TokenType::Identifier;
    }

    if (current().type == TokenType::If)
        return parse_if();

    if (current().type == TokenType::While)
        return parse_while();

    if (match(TokenType::Break))
    {
        Statement statement;
        statement.type = Statement::Break;
        expect(TokenType::Newline);
        return statement;
    }

    if (match(TokenType::Continue))
    {
        Statement statement;
        statement.type = Statement::Continue;
        expect(TokenType::Newline);
        return statement;
    }

    if (match(TokenType::Return))
    {
        Statement statement;
        statement.type = Statement::Return;
        statement.expression = parse_expression();

        expect(TokenType::Newline);

        return statement;
    }

    if (current().type == TokenType::Identifier &&
        position + 1 < tokens.size() &&
        (tokens[position + 1].type == TokenType::Increment ||
         tokens[position + 1].type == TokenType::Decrement))
    {
        Statement statement;
        statement.type = Statement::Assignment;
        statement.target = std::make_unique<Expression>();
        statement.target->type = Expression::Variable;
        statement.target->name = advance().value;

        const TokenType operation = advance().type;
        statement.expression = std::make_unique<Expression>();
        statement.expression->type = Expression::Binary;
        statement.expression->op =
            operation == TokenType::Increment ? "+" : "-";
        statement.expression->left = std::make_unique<Expression>();
        statement.expression->left->type = Expression::Variable;
        statement.expression->left->name = statement.target->name;
        statement.expression->right = std::make_unique<Expression>();
        statement.expression->right->type = Expression::Integer;
        statement.expression->right->value = 1;

        expect(TokenType::Newline);
        return statement;
    }

    if (current().type == TokenType::Int ||
        current().type == TokenType::Unsigned ||
        current().type == TokenType::Char ||
        current().type == TokenType::Str ||
        identifier_type_declaration)
    {
        Statement statement;
        statement.type = Statement::VariableDeclaration;
        statement.declared_type = parse_type();

        if (current().type != TokenType::Identifier)
            throw std::runtime_error("Expected variable name");

        statement.name = advance().value;

        if (match(TokenType::LeftBracket))
        {
            if (match(TokenType::RightBracket))
                statement.declared_type += "[]";
            else
            {
                if (current().type != TokenType::Integer)
                    throw std::runtime_error("Array size must be an integer");
                statement.declared_type += "[" + advance().value + "]";
                expect(TokenType::RightBracket);
            }
        }

        if (current().type == TokenType::LeftParen)
        {
            advance();
            statement.constructor_arguments = parse_arguments();
            expect(TokenType::RightParen);
        }
        else if (match(TokenType::Equal))
            statement.expression = parse_expression();

        expect(TokenType::Newline);

        return statement;
    }

    if (current().type == TokenType::Identifier &&
        position + 1 < tokens.size() &&
        tokens[position + 1].type == TokenType::LeftParen)
    {
        Statement statement;
        statement.type = Statement::ExpressionStatement;
        statement.expression = parse_call();
        expect(TokenType::Newline);
        return statement;
    }

    Statement statement;
    statement.target = parse_expression();

    if (match(TokenType::Equal))
    {
        statement.type = Statement::Assignment;
        statement.expression = parse_expression();
    }
    else
    {
        statement.type = Statement::ExpressionStatement;
        statement.expression = std::move(statement.target);
    }

    expect(TokenType::Newline);
    return statement;
}

Statement Parser::parse_assembly()
{
    Statement statement;
    statement.type = Statement::Assembly;

    expect(TokenType::Asm);
    expect(TokenType::Colon);
    expect(TokenType::Newline);
    expect(TokenType::Indent);

    if (current().type != TokenType::AssemblyText)
        throw std::runtime_error(
            "Expected assembly block at line " +
            std::to_string(current().line)
        );

    statement.assembly = advance().value;
    expect(TokenType::Dedent);
    return statement;
}

Statement Parser::parse_ansic()
{
    Statement statement;
    statement.type = Statement::C11;

    expect(TokenType::C11);
    expect(TokenType::Colon);
    expect(TokenType::Newline);
    expect(TokenType::Indent);
    if (current().type != TokenType::C11Text)
        throw std::runtime_error(
            "Expected ANSI C block at line " +
            std::to_string(current().line)
        );

    statement.c = advance().value;
    expect(TokenType::Dedent);
    return statement;
}

Statement Parser::parse_if()
{
    Statement statement;
    statement.type = Statement::If;

    expect(TokenType::If);

    statement.condition = parse_comparison();

    expect(TokenType::Colon);
    expect(TokenType::Newline);
    expect(TokenType::Indent);

    statement.body = parse_block();

    if (match(TokenType::Else))
    {
        expect(TokenType::Colon);
        expect(TokenType::Newline);
        expect(TokenType::Indent);

        statement.else_body = parse_block();
    }

    return statement;
}

Statement Parser::parse_while()
{
    Statement statement;
    statement.type = Statement::While;

    expect(TokenType::While);

    statement.condition = parse_comparison();

    expect(TokenType::Colon);
    expect(TokenType::Newline);
    expect(TokenType::Indent);

    statement.body = parse_block();

    return statement;
}

std::unique_ptr<Expression> Parser::parse_expression()
{
    return parse_comparison();
}

std::unique_ptr<Expression> Parser::parse_comparison()
{
    auto left = parse_additive();

    TokenType type = current().type;

    if (type == TokenType::EqualEqual ||
        type == TokenType::NotEqual ||
        type == TokenType::Greater ||
        type == TokenType::Less ||
        type == TokenType::GreaterEqual ||
        type == TokenType::LessEqual)
    {
        std::string op = advance().value;
        auto right = parse_additive();

        auto expression = std::make_unique<Expression>();

        expression->type = Expression::Binary;
        expression->op = op;
        expression->left = std::move(left);
        expression->right = std::move(right);

        return expression;
    }

    return left;
}

std::unique_ptr<Expression> Parser::parse_additive()
{
    auto left = parse_multiplicative();

    while (current().type == TokenType::Plus ||
           current().type == TokenType::Minus)
    {
        std::string op = advance().value;
        auto right = parse_multiplicative();

        auto expression = std::make_unique<Expression>();

        expression->type = Expression::Binary;
        expression->op = op;
        expression->left = std::move(left);
        expression->right = std::move(right);

        left = std::move(expression);
    }

    return left;
}

std::unique_ptr<Expression> Parser::parse_multiplicative()
{
    auto left = parse_unary();

    while (current().type == TokenType::Star ||
           current().type == TokenType::Slash ||
           current().type == TokenType::Percent)
    {
        std::string op = advance().value;
        auto right = parse_unary();

        auto expression = std::make_unique<Expression>();
        expression->type = Expression::Binary;
        expression->op = op;
        expression->left = std::move(left);
        expression->right = std::move(right);

        left = std::move(expression);
    }

    return left;
}

std::unique_ptr<Expression> Parser::parse_power()
{
    auto left = parse_postfix();

    if (match(TokenType::Power))
    {
        auto right = parse_unary();
        auto expression = std::make_unique<Expression>();
        expression->type = Expression::Binary;
        expression->op = "**";
        expression->left = std::move(left);
        expression->right = std::move(right);
        return expression;
    }

    return left;
}
std::unique_ptr<Expression> Parser::parse_primary()
{
    if (match(TokenType::LeftBracket))
    {
        auto expression = std::make_unique<Expression>();
        expression->type = Expression::ArrayLiteral;

        if (!match(TokenType::RightBracket))
        {
            while (true)
            {
                expression->arguments.push_back(parse_expression());
                if (!match(TokenType::Comma))
                    break;
            }
            expect(TokenType::RightBracket);
        }

        return expression;
    }

    if (current().type == TokenType::Integer)
    {
        auto expression = std::make_unique<Expression>();

        expression->type = Expression::Integer;
        expression->value = std::stoi(advance().value);

        return expression;
    }

    if (current().type == TokenType::Character)
    {
        auto expression = std::make_unique<Expression>();
        expression->type = Expression::Character;
        expression->character_value = std::stoi(advance().value);
        return expression;
    }

    if (current().type == TokenType::String)
    {
        auto expression = std::make_unique<Expression>();

        expression->type = Expression::String;
        expression->string_value = advance().value;

        return expression;
    }

    if (current().type == TokenType::Identifier ||
        current().type == TokenType::Int)
    {
        size_t lookahead = position + 1;
        while (lookahead + 1 < tokens.size() &&
               tokens[lookahead].type == TokenType::Dot &&
               tokens[lookahead + 1].type == TokenType::Identifier)
            lookahead += 2;
        if (lookahead < tokens.size() &&
            tokens[lookahead].type == TokenType::LeftParen)
        {
            return parse_call();
        }
    }

    if (current().type == TokenType::Identifier)
    {
        auto expression = std::make_unique<Expression>();

        expression->type = Expression::Variable;
        expression->name = advance().value;

        return expression;
    }
    if (current().type == TokenType::LeftParen)
    {
        advance();

        auto expression = parse_expression();

        if (current().type != TokenType::RightParen)
            throw std::runtime_error("Expected ')'");

        advance();

        return expression;
    }

    throw std::runtime_error(
        "Expected expression at line " +
        std::to_string(current().line)
    );
}

std::unique_ptr<Expression> Parser::parse_postfix()
{
    auto expression = parse_primary();

    while (true)
    {
        if (match(TokenType::LeftBracket))
        {
            auto index = std::make_unique<Expression>();
            index->type = Expression::Index;
            index->left = std::move(expression);
            index->right = parse_expression();
            expect(TokenType::RightBracket);
            expression = std::move(index);
        }
        else if (current().type == TokenType::Increment ||
                 current().type == TokenType::Decrement)
        {
            const TokenType operation = advance().type;
            auto postfix = std::make_unique<Expression>();
            postfix->type = operation == TokenType::Increment
                ? Expression::PostIncrement
                : Expression::PostDecrement;
            postfix->left = std::move(expression);
            expression = std::move(postfix);
        }
        else if (match(TokenType::Dot))
        {
            if (current().type != TokenType::Identifier)
                throw std::runtime_error("Expected member name after '.'");
            auto member = std::make_unique<Expression>();
            member->type = Expression::Member;
            member->left = std::move(expression);
            member->name = advance().value;
            expression = std::move(member);
        }
        else
        {
            break;
        }
    }

    return expression;
}

std::unique_ptr<Expression> Parser::parse_unary()
{
    if (current().type == TokenType::Star ||
        current().type == TokenType::Ampersand)
    {
        const TokenType operation = advance().type;
        auto expression = std::make_unique<Expression>();
        expression->type = operation == TokenType::Star
            ? Expression::Dereference
            : Expression::AddressOf;
        expression->left = parse_unary();
        return expression;
    }

    if (current().type == TokenType::Minus)
    {
        advance();

        auto expression = std::make_unique<Expression>();
        expression->type = Expression::Binary;
        expression->op = "-";
        expression->left = std::make_unique<Expression>();

        expression->left->type = Expression::Integer;
        expression->left->value = 0;

        expression->right = parse_unary();

        return expression;
    }

    return parse_power();
}

std::unique_ptr<Expression> Parser::parse_call()
{
    auto expression = std::make_unique<Expression>();

    expression->type = Expression::Call;
    expression->name = advance().value;
    while (match(TokenType::Dot))
    {
        if (current().type != TokenType::Identifier)
            throw std::runtime_error(
                "Expected function name after '.'"
            );
        expression->name += "." + advance().value;
    }

    expect(TokenType::LeftParen);
    expression->arguments = parse_arguments();
    expect(TokenType::RightParen);

    return expression;
}

std::vector<std::unique_ptr<Expression>> Parser::parse_arguments()
{
    std::vector<std::unique_ptr<Expression>> arguments;
    if (current().type == TokenType::RightParen)
        return arguments;

    while (true)
    {
        arguments.push_back(parse_expression());
        if (!match(TokenType::Comma))
            break;
    }

    return arguments;
}
