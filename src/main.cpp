#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <exception>
#include <cerrno>
#include <cstring>
#include <filesystem>
#include <iterator>
#include <set>
#include <stdexcept>
#include <sys/wait.h>
#include <unistd.h>

#include "lexer.hpp"
#include "parser.hpp"
#include "semantic.hpp"
#include "codegen.hpp"

#ifndef PYA_STDLIB_DIR
#define PYA_STDLIB_DIR "/usr/local/lib/pya"
#endif

static void append_program(Program& destination, Program source)
{
    auto append = [](auto& target, auto& values)
    {
        target.insert(
            target.end(),
            std::make_move_iterator(values.begin()),
            std::make_move_iterator(values.end())
        );
    };

    append(destination.typedefs, source.typedefs);
    append(destination.structs, source.structs);
    append(destination.classes, source.classes);
    append(destination.externals, source.externals);
    append(destination.functions, source.functions);
    append(destination.namespaces, source.namespaces);
}

static std::filesystem::path resolve_import_path(
    const std::filesystem::path& importing_path,
    const std::string& imported_path
);

static Program load_program(
    const std::filesystem::path& input_path,
    std::set<std::filesystem::path>& loaded,
    std::set<std::filesystem::path>& loading
)
{
    std::filesystem::path path =
        std::filesystem::weakly_canonical(input_path);
    if (path.extension().empty())
        path += ".pya";
    path = std::filesystem::weakly_canonical(path);

    if (loaded.count(path))
        return {};
    if (loading.count(path))
        throw std::runtime_error(
            "Circular import involving: " + path.string()
        );

    std::ifstream input(path);
    if (!input)
        throw std::runtime_error(
            "Cannot open input file: " + path.string()
        );

    std::stringstream buffer;
    buffer << input.rdbuf();
    Lexer lexer(buffer.str());
    std::vector<Token> tokens = lexer.tokenize();
    Parser parser(tokens);
    Program program = parser.parse();

    loading.insert(path);
    Program result;
    for (const auto& imported_path : program.imports)
    {
        append_program(
            result,
            load_program(
                resolve_import_path(path, imported_path),
                loaded,
                loading
            )
        );
    }
    append_program(result, std::move(program));

    loading.erase(path);
    loaded.insert(path);
    return result;
}

static std::filesystem::path resolve_import_path(
    const std::filesystem::path& importing_path,
    const std::string& imported_path
)
{
    std::filesystem::path path(imported_path);
    if (path.extension().empty())
        path += ".pya";
    if (path.is_absolute())
        return path;

    const std::filesystem::path local_path =
        importing_path.parent_path() / path;
    if (std::filesystem::exists(local_path))
        return local_path;

    const std::filesystem::path stdlib_path =
        std::filesystem::path(PYA_STDLIB_DIR) / path;
    if (std::filesystem::exists(stdlib_path))
        return stdlib_path;

    return local_path;
}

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
                  << "Creates the assembly, and object files\n";
        return 1;
    }

    try
    {
        std::set<std::filesystem::path> loaded;
        std::set<std::filesystem::path> loading;
        Program program = load_program(argv[1], loaded, loading);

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

        run_command({
            "nasm", "-f", "elf64",
            "-o", object_path.string(), assembly_path.string()
        });

        if (!codegen.inline_c_blocks().empty())
        {
            std::vector<std::string> c_object_paths;

            for (size_t i = 0;
                 i < codegen.inline_c_blocks().size();
                 ++i)
            {
                const auto& block = codegen.inline_c_blocks()[i];
                const std::filesystem::path c_source_path =
                    assembly_path.parent_path() /
                    (assembly_path.stem().string() +
                     ".inline_c_" + std::to_string(i) + ".c");
                std::filesystem::path c_object_path = c_source_path;
                c_object_path.replace_extension(".o");

                std::ofstream c_source(c_source_path);
                if (!c_source)
                    throw std::runtime_error(
                        "Cannot create inline C source file"
                    );

                c_source
                    << "void " << block.first << "(void)\n"
                    << "{\n"
                    << block.second
                    << "\n}\n";
                c_source.close();

                if (!c_source)
                    throw std::runtime_error(
                        "Failed to write inline C source file"
                    );

                run_command({
                    "gcc", "-std=c11", "-fPIC", "-c",
                    "-o", c_object_path.string(),
                    c_source_path.string()
                });
                c_object_paths.push_back(c_object_path.string());
            }

            const std::filesystem::path merged_object =
                assembly_path.parent_path() /
                (assembly_path.stem().string() + ".merged.o");

            std::vector<std::string> link_arguments = {
                "ld", "-r", "-o", merged_object.string(),
                object_path.string()
            };
            link_arguments.insert(
                link_arguments.end(),
                c_object_paths.begin(),
                c_object_paths.end()
            );
            run_command(link_arguments);

            run_command({"rm", object_path.string()});
            run_command({"mv", merged_object.string(), object_path.string()});

            for (size_t i = 0;
                 i < codegen.inline_c_blocks().size();
                 ++i)
            {
                const std::filesystem::path c_source =
                    assembly_path.parent_path() /
                    (assembly_path.stem().string() +
                     ".inline_c_" + std::to_string(i) + ".c");
                std::filesystem::path c_object_path = c_source;
                c_object_path.replace_extension(".o");
                run_command({"rm", c_source.string()});
                run_command({"rm", c_object_path.string()});
            }
        }

        run_command({
            "rm", assembly_path.string()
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
