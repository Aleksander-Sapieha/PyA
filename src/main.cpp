#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <exception>
#include <cerrno>
#include <cstring>
#include <filesystem>
#include <stdexcept>
#include <sys/wait.h>
#include <unistd.h>

#include "lexer.hpp"
#include "parser.hpp"
#include "semantic.hpp"
#include "codegen.hpp"

static void run_command(const std::vector<std::string>& arguments)
{
    std::vector<char*> command;
    command.reserve(arguments.size() + 1);

    for (const auto& argument : arguments)
        command.push_back(const_cast<char*>(argument.c_str()));

    command.push_back(nullptr);

    pid_t pid = fork();

    if (pid == -1)
        throw std::runtime_error(
            "Cannot start " + arguments.front() + ": " +
            std::strerror(errno)
        );

    if (pid == 0)
    {
        execvp(command[0], command.data());
        std::cerr << "Cannot execute " << arguments.front()
                  << ": " << std::strerror(errno) << "\n";
        _exit(127);
    }

    int status;
    while (waitpid(pid, &status, 0) == -1)
    {
        if (errno != EINTR)
            throw std::runtime_error(
                "Cannot wait for " + arguments.front() + ": " +
                std::strerror(errno)
            );
    }

    if (!WIFEXITED(status) || WEXITSTATUS(status) != 0)
    {
        const std::string result =
            WIFEXITED(status)
                ? "exit code " + std::to_string(WEXITSTATUS(status))
                : "termination by signal " +
                      std::to_string(WTERMSIG(status));
        throw std::runtime_error(
            arguments.front() + " failed with " + result
        );
    }
}

int main(int argc, char** argv)
{
    if (argc != 3)
    {
        std::cerr << "Usage: pya <input.pya> <output.asm>\n"
                  << "Creates the assembly, object, and executable files.\n";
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
        output.close();

        if (!output)
        {
            std::cerr << "Error: Failed to write assembly file.\n";
            return 1;
        }

        std::filesystem::path assembly_path(argv[2]);
        std::filesystem::path object_path = assembly_path;
        object_path.replace_extension(".o");

        std::filesystem::path executable_path = assembly_path;
        executable_path.replace_extension();

        run_command({
            "nasm", "-f", "elf64",
            "-o", object_path.string(), assembly_path.string()
        });

        std::cout << "Compilation successful!\n";
        std::cout << "Assembly written to: "
                  << argv[2] << "\n";
        std::cout << "Object written to: "
                  << object_path.string() << "\n";
    }
    catch (const std::exception& e)
    {
        std::cerr << "Compiler error: "
                  << e.what() << "\n";

        return 1;
    }

    return 0;
}
