#include "utilities.hpp"
#include <iostream>

namespace utils {
    template<typename... Args>
    void errorln(const std::string& message, Args... args)
    {
        std::cerr << message;
        ((std::cerr << " " << args), ...);
        std::cerr << "\n";
    }

    template<typename... Args>
    void println(const std::string& message, Args... args)
    {
        std::cout << message;
        ((std::cout << " " << args), ...);
        std::cout << "\n";
    }

    template<typename... Args>
    void print(const std::string& message, Args... args)
    {
        std::cout << message;
        ((std::cout << " " << args), ...);
    }
}