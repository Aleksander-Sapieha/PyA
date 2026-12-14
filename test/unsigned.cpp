extern "C" int unsigned_compare();
extern "C" int unsigned_divide();
extern "C" int typedef_unsigned_compare();
extern "C" int typedef_unsigned_divide();

int main()
{
    return unsigned_compare() == 1 && unsigned_divide() == 2147483647 &&
        typedef_unsigned_compare() == 1 &&
        typedef_unsigned_divide() == 2147483647
        ? 0
        : 1;
}
