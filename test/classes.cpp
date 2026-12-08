#include <cstring>

extern "C" const char* label_text();
extern "C" int run();

int main()
{
    return run() == 33 && std::strcmp(label_text(), "class") == 0 ? 0 : 1;
}
