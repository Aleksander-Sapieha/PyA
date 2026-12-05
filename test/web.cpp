#include <cstring>

extern "C" int web_test();

namespace
{
struct Header
{
    char* value;
    Header* next;
};

char easy_handle;
const char* current_url;
const char* current_body;
Header* current_headers;
Header header_nodes[4];
int init_calls;
int setopt_calls;
int perform_calls;
int cleanup_calls;
int header_append_calls;
int header_free_calls;
int header_count;
}

extern "C" char* curl_easy_init()
{
    ++init_calls;
    return &easy_handle;
}

extern "C" int curl_easy_setopt(char* handle, int option, char* value)
{
    ++setopt_calls;
    if (handle != &easy_handle || value == nullptr)
        return 1;
    if (option == 10002)
    {
        current_url = value;
        return std::strcmp(value, "https://setup-error.test") == 0
                ? 42
                : 0;
    }
    if (option == 10015)
    {
        current_body = value;
        return std::strcmp(current_url, "https://body-error.test") == 0
                ? 44
                : 0;
    }
    if (option == 10023)
    {
        current_headers = reinterpret_cast<Header*>(value);
        return std::strcmp(current_url, "https://header-error.test") == 0
                ? 43
                : 0;
    }
    return 1;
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

extern "C" char* curl_slist_append(char* list, char* value)
{
    ++header_append_calls;
    if (value == nullptr || header_count == 4)
        return nullptr;
    Header* node = &header_nodes[header_count++];
    node->value = value;
    node->next = nullptr;
    if (list == nullptr)
        return reinterpret_cast<char*>(node);
    Header* tail = reinterpret_cast<Header*>(list);
    while (tail->next != nullptr)
        tail = tail->next;
    tail->next = node;
    return list;
}

extern "C" int curl_slist_free_all(char* list)
{
    ++header_free_calls;
    return list != nullptr ? 0 : 1;
}

int main()
{
    if (web_test() != 0)
        return 1;
    if (init_calls != 7 || setopt_calls != 12 || perform_calls != 4 ||
        cleanup_calls != 7 || header_append_calls != 2 ||
        header_free_calls != 1 || header_count != 2)
        return 2;
    if (std::strcmp(current_url, "https://header-error.test") != 0 ||
        current_headers != &header_nodes[0] ||
        std::strcmp(
            header_nodes[0].value,
            "Content-Type: application/json"
        ) != 0 ||
        std::strcmp(header_nodes[1].value, "X-Test: yes") != 0 ||
        std::strcmp(current_body, "{\"answer\":42}") != 0)
        return 3;
    return 0;
}
