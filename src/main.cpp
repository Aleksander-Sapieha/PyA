#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <exception>

#include "lexer.hpp"
#include "parser.hpp"
#include "semantic.hpp"
#include "codegen.hpp"

int main(int argc, char** argv)
{
    if (argc != 3)
    {
        std::cerr << "Usage: pya <input.pya> <output.asm>\n";
        return 1;
    }

    try
    {
        // Read source
        std::ifstream input(argv[1]);

        if (!input)
        {
            std::cerr << "Error: Cannot open input file.\n";
            return 1;
        }

        std::stringstream buffer;
        buffer << input.rdbuf();

        std::string source = buffer.str();

        // Lexical analysis
        Lexer lexer(source);
        std::vector<Token> tokens = lexer.tokenize();

        // Parsing
        Parser parser(tokens);
        Program program = parser.parse();

        // Semantic analysis
        SemanticAnalyzer semantic;

        if (!semantic.analyze(program))
        {
            std::cerr << "Semantic error: "
                      << semantic.error() << "\n";
            return 1;
        }

        // Code generation
        CodeGenerator codegen;
        std::string assembly = codegen.generate(program);

        // Write assembly
        std::ofstream output(argv[2]);

        if (!output)
        {
            std::cerr << "Error: Cannot create output file.\n";
            return 1;
        }

        output << assembly;

        std::cout << "Compilation successful!\n";
        std::cout << "Assembly written to: "
                  << argv[2] << "\n";
    }
    catch (const std::exception& e)
    {
        std::cerr << "Compiler error: "
                  << e.what() << "\n";

        return 1;
    }

    return 0;
}
