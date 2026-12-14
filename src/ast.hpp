#pragma once

#include <memory>
#include <string>
#include <vector>

struct Expression {
    enum Type {
        Integer,
        Character,
        String,
        Variable,
        Binary,
        Call,
        Index,
        Member,
        AddressOf,
        Dereference,
        PostIncrement,
        PostDecrement,
        ArrayLiteral
    };

    Type type;

    int value = 0;
    int character_value = 0;
    std::string name;
    std::string op;
    std::string string_value;

    std::unique_ptr<Expression> left;
    std::unique_ptr<Expression> right;

    std::vector<std::unique_ptr<Expression>> arguments;
};

struct Typedef
{
    std::string name;
    std::string target_type;
};

struct StructField
{
    std::string name;
    std::string type;
};

struct StructDefinition
{
    std::string name;
    std::vector<StructField> fields;
};

struct Statement {
    enum Type {
        VariableDeclaration,
        Assignment,
        Return,
        If,
        ExpressionStatement,
        While,
        Break,
        Continue,
        Assembly,
        C11,
        Label,
        Goto,
    };

    Type type;

    std::string name;
    std::string op;
    std::string declared_type;
    std::string assembly;
    std::string c;

    std::unique_ptr<Expression> expression;
    std::unique_ptr<Expression> condition;
    std::unique_ptr<Expression> target;
    std::vector<std::unique_ptr<Expression>> constructor_arguments;

    std::vector<Statement> body;
    std::vector<Statement> else_body;
};

struct ExternalFunction {
    std::string name;
    std::string return_type;

    std::vector<std::string> parameter_types;
    std::vector<std::string> parameter_names;
};

struct Function {
    std::string name;
    std::string return_type;

    std::vector<std::string> parameter_types;
    std::vector<std::string> parameter_names;

    std::vector<Statement> body;
};

struct ClassDefinition
{
    std::string name;
    std::vector<StructField> fields;
    std::vector<Function> methods;
};

struct NamespaceDefinition
{
    std::string name;
    std::vector<Typedef> typedefs;
    std::vector<StructDefinition> structs;
    std::vector<ClassDefinition> classes;
    std::vector<ExternalFunction> externals;
    std::vector<Function> functions;
};

struct Program {
    std::vector<std::string> imports;
    std::vector<Typedef> typedefs;
    std::vector<StructDefinition> structs;
    std::vector<ClassDefinition> classes;
    std::vector<ExternalFunction> externals;
    std::vector<Function> functions;
    std::vector<NamespaceDefinition> namespaces;
};