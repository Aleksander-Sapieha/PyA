#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <string>
#include <unistd.h>

extern "C" const char* __pya_ns_2_io_5_getln();
extern "C" int __pya_ns_2_io_6_freeln(const char*);

static bool check_lines(const std::string& input, const std::string& first,
                        const std::string& second)
{
    FILE* file = std::tmpfile();
    if (!file)
        return false;
    bool ok = std::fwrite(input.data(), 1, input.size(), file) == input.size()
        && std::fflush(file) == 0
        && std::fseek(file, 0, SEEK_SET) == 0
        && dup2(fileno(file), STDIN_FILENO) >= 0;
    std::fclose(file);
    if (!ok)
        return false;

    const char* a = __pya_ns_2_io_5_getln();
    const char* b = __pya_ns_2_io_5_getln();
    ok = a && b && first == a && second == b;
    if (a)
        ok = __pya_ns_2_io_6_freeln(a) == 0 && ok;
    if (b)
        ok = __pya_ns_2_io_6_freeln(b) == 0 && ok;
    return ok;
}

int main()
{
    if (!check_lines("hello\nworld\n", "hello", "world")
        || !check_lines("\nlast", "", "last")
        || !check_lines("", "", "")
        || !check_lines(std::string(4087, 'a') + "\nnext\n",
                        std::string(4087, 'a'), "next")
        || !check_lines(std::string(100000, 'x') + "\nend\n",
                        std::string(100000, 'x'), "end"))
        return 1;

    int fd = open("/dev/null", O_WRONLY);
    if (fd < 0 || dup2(fd, STDIN_FILENO) < 0)
        return 1;
    close(fd);
    return __pya_ns_2_io_5_getln() == nullptr ? 0 : 1;
}
