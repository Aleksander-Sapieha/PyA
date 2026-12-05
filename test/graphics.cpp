#include <cstring>

extern "C" int graphics_test();

namespace
{
char window_handle;
char renderer_handle;
int init_calls;
int quit_calls;
int window_calls;
int renderer_calls;
int destroy_window_calls;
int destroy_renderer_calls;
int color_calls;
int clear_calls;
int point_calls;
int line_calls;
int present_calls;
int lines[7][4];
}

extern "C" int SDL_Init(int flags)
{
    ++init_calls;
    return flags == 32 ? 0 : 1;
}

extern "C" int SDL_Quit()
{
    ++quit_calls;
    return 0;
}

extern "C" char* SDL_CreateWindow(
    char* title,
    int x,
    int y,
    int width,
    int height,
    int flags
)
{
    ++window_calls;
    if (std::strcmp(title, "graphics test") != 0 ||
        x != 536805376 || y != 536805376 ||
        width != 320 || height != 200 || flags != 4)
        return nullptr;
    return &window_handle;
}

extern "C" int SDL_DestroyWindow(char* window)
{
    ++destroy_window_calls;
    return window == &window_handle ? 0 : 1;
}

extern "C" char* SDL_CreateRenderer(char* window, int index, int flags)
{
    ++renderer_calls;
    if (window != &window_handle || index != -1 || flags != 0)
        return nullptr;
    return &renderer_handle;
}

extern "C" int SDL_DestroyRenderer(char* renderer)
{
    ++destroy_renderer_calls;
    return renderer == &renderer_handle ? 0 : 1;
}

extern "C" int SDL_SetRenderDrawColor(
    char* renderer,
    int red,
    int green,
    int blue,
    int alpha
)
{
    ++color_calls;
    return renderer == &renderer_handle &&
            red == 10 && green == 20 && blue == 30 && alpha == 255
        ? 0
        : 1;
}

extern "C" int SDL_RenderClear(char* renderer)
{
    ++clear_calls;
    return renderer == &renderer_handle ? 0 : 1;
}

extern "C" int SDL_RenderDrawPoint(char* renderer, int x, int y)
{
    ++point_calls;
    return renderer == &renderer_handle && x == 7 && y == 9 ? 0 : 1;
}

extern "C" int SDL_RenderDrawLine(
    char* renderer,
    int x1,
    int y1,
    int x2,
    int y2
)
{
    if (renderer != &renderer_handle || line_calls >= 7)
        return 1;
    lines[line_calls][0] = x1;
    lines[line_calls][1] = y1;
    lines[line_calls][2] = x2;
    lines[line_calls][3] = y2;
    ++line_calls;
    return 0;
}

extern "C" int SDL_RenderPresent(char* renderer)
{
    ++present_calls;
    return renderer == &renderer_handle ? 0 : 1;
}

int main()
{
    if (graphics_test() != 0)
        return 1;
    if (init_calls != 1 || quit_calls != 1 || window_calls != 1 ||
        renderer_calls != 1 || destroy_window_calls != 1 ||
        destroy_renderer_calls != 1 || color_calls != 1 ||
        clear_calls != 1 || point_calls != 1 || line_calls != 7 ||
        present_calls != 1)
        return 2;
    const int expected[7][4] = {
        {1, 2, 3, 4},
        {10, 20, 13, 20},
        {13, 20, 13, 22},
        {13, 22, 10, 22},
        {10, 22, 10, 20},
        {5, 6, 7, 6},
        {5, 7, 7, 7}
    };
    if (std::memcmp(lines, expected, sizeof(expected)) != 0)
        return 3;
    return 0;
}
