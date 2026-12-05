#include <cstring>

extern "C" int web_test();

namespace
{
char easy_handle;
const char* current_url;
int init_calls;
int setopt_calls;
int perform_calls;
int cleanup_calls;
}

extern "C" char* curl_easy_init()
{
    ++init_calls;
    return &easy_handle;
}

extern "C" int curl_easy_setopt(char* handle, int option, char* value)
{
    ++setopt_calls;
    if (handle != &easy_handle || option != 10002 || value == nullptr)
        return 1;
    current_url = value;
    return std::strcmp(value, "https://setup-error.test") == 0 ? 42 : 0;
}

extern "C" int curl_easy_perform(char* handle)
{
    ++perform_calls;
    if (handle != &easy_handle)
        return 1;
    return std::strcmp(current_url, "https://perform-error.test") == 0
        ? 7
        : 0;
}

extern "C" int curl_easy_cleanup(char* handle)
{
    if (handle != &easy_handle)
        return 1;
    ++cleanup_calls;
    return 0;
}

int main()
{
    if (web_test() != 0)
        return 1;
    return init_calls == 3 && setopt_calls == 3 && perform_calls == 2 &&
            cleanup_calls == 3
        ? 0
        : 2;
}
