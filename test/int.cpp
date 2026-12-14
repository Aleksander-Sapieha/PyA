#include <climits>
#include <cstdint>
#include <cstring>
#include <string>

extern "C" const char* convert_to_string(
    int value,
    char* buffer,
    unsigned int buffer_size
);

static bool converts_to(
    int value,
    unsigned int buffer_size,
    const std::string& expected
)
{
    char buffer[16];
    std::memset(buffer, 0x7f, sizeof(buffer));

    const char* result = convert_to_string(
        value,
        buffer,
        buffer_size
    );
    if (!result || expected != result)
        return false;
    if (buffer_size > 0)
    {
        const auto result_address =
            reinterpret_cast<std::uintptr_t>(result);
        const auto buffer_address =
            reinterpret_cast<std::uintptr_t>(buffer);
        if (result_address < buffer_address ||
            result_address >= buffer_address + buffer_size)
            return false;
    }
    return buffer_size >= sizeof(buffer) ||
        buffer[buffer_size] == 0x7f;
}

int main()
{
    return converts_to(0, 12, "0") &&
            converts_to(12345, 12, "12345") &&
            converts_to(-12345, 12, "-12345") &&
            converts_to(INT_MAX, 12, "2147483647") &&
            converts_to(INT_MIN, 12, "-2147483648") &&
            converts_to(42, 1, "") &&
            converts_to(-42, 2, "") &&
            converts_to(-123, 3, "-3") &&
            converts_to(42, 0, "")
        ? 0
        : 1;
}
