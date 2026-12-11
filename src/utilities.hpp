#include <string>

namespace utils {
    template<typename... Args>
    void errorln(const std::string& message, Args... args);

    template<typename... Args>
    void println(const std::string& message, Args... args);

    template<typename... Args>
    void print(const std::string& message, Args... args);
}