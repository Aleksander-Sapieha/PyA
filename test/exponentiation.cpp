#include <iostream>

extern "C" int power(int base, int exponent);
extern "C" int nested();
extern "C" int combined();
extern "C" int side_effects();

int main()
{
    struct TestCase
    {
        const char* name;
        int actual;
        int expected;
    };

    const TestCase cases[] = {
        {"positive exponent", power(2, 3), 8},
        {"zero exponent", power(7, 0), 1},
        {"negative exponent", power(2, -1), 0},
        {"negative base", power(-2, 3), -8},
        {"right-associative powers", nested(), 512},
        {"surrounding arithmetic", combined(), 37},
        {"operand side effects", side_effects(), 438},
    };

    for (const auto& test : cases)
    {
        if (test.actual != test.expected)
        {
            std::cerr << test.name << ": expected " << test.expected
                      << ", got " << test.actual << '\n';
            return 1;
        }
    }

    return 0;
}
