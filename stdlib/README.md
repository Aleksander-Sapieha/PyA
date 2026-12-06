# Standard library

Import the modules needed by a program from its `.pya` file:

```pya
import "stdlib/io.pya"
import "stdlib/random.pya"
import "stdlib/web.pya"

def main() -> int:
    io.puts("Hello from PyA")
    web.get("https://example.com")
    return random.next()
```

Install PyA and its standard library with `make install` (use `sudo` if
installing to the default `/usr/local` prefix). The compiler then resolves
these imports from the installed library when they are not found beside the
importing file. To install elsewhere, use the same prefix for both components:
`make install PREFIX=/path/to/prefix`.

`io` provides `putchar(int)`, `getchar()`, and `puts(str)` through the
platform C library. `random.next()` returns the next value from the C library's
`rand()` generator. External declarations use the language's `External`
keyword.

`json.pya` provides JSON parsing, serialization, value construction, and
primitive access through json-c. `xml.pya` provides XML document parsing,
root/content/property access, and cleanup through libxml2. Programs using
these modules must link with `-ljson-c` and `-lxml2`, respectively.

`web.pya` provides `web.get(url)` and `web.post(url, body)`. Both write the
response body to standard output and return libcurl's result code. POST uses
the supplied body as `CURLOPT_POSTFIELDS`. Use `web.headers(header)` and
`web.add_header(headers, header)` to build a curl header list, then pass it to
`web.get_with_headers(url, headers)` or
`web.post_with_headers(url, body, headers)`. Header lists remain owned by the
caller and must be released with `web.free_headers(headers)`. Programs using
this module must link with `-lcurl`.

`graphics.pya` provides an SDL2-backed 2D drawing API for window and renderer
creation, color selection, clearing, points, lines, outlined and filled
rectangles, and presentation. Initialize with `graphics.init()` and release
the renderer, window, and SDL with `graphics.destroy_renderer()`,
`graphics.destroy_window()`, and `graphics.quit()`. Colors use values from 0
to 255; rectangle widths and heights must be positive. Programs using this
module must link with `-lSDL2` and have the SDL2 development library installed.

`start.asm` is an optional bare Linux x86-64 NASM entry point. Assemble it and
link it with a generated object to create an executable that starts at `_start`;
it invokes `main()` and exits with its return value. It does not initialize the
C runtime, so programs using `io` or other C library functions must instead be
linked through the system C runtime using its normal `main()` entry point.
