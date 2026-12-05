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

`io` provides `putchar(int)`, `getchar()`, and `puts(str)` through the
platform C library. `random.next()` returns the next value from the C library's
`rand()` generator. External declarations use the language's `External`
keyword.

`json.pya` provides JSON parsing, serialization, value construction, and
primitive access through json-c. `xml.pya` provides XML document parsing,
root/content/property access, and cleanup through libxml2. Programs using
these modules must link with `-ljson-c` and `-lxml2`, respectively.

`web.pya` provides `web.get(url)`, which performs an HTTP GET, writes the
response body to standard output, and returns libcurl's result code. Programs
using this module must link with `-lcurl`.

`start.asm` is an optional bare Linux x86-64 NASM entry point. Assemble it and
link it with a generated object to create an executable that starts at `_start`;
it invokes `main()` and exits with its return value. It does not initialize the
C runtime, so programs using `io` or other C library functions must instead be
linked through the system C runtime using its normal `main()` entry point.
