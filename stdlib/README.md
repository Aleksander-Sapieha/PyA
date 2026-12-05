# Standard library

Import the modules needed by a program from its `.pya` file:

```pya
import "stdlib/io.pya"
import "stdlib/random.pya"

def main() -> int:
    io.puts("Hello from PyA")
    return random.next()
```

`io` provides `putchar(int)`, `getchar()`, and `puts(str)` through the
platform C library. `random.next()` returns the next value from the C library's
`rand()` generator. External declarations use the language's `External`
keyword.

`start.asm` is an optional bare Linux x86-64 NASM entry point. Assemble it and
link it with a generated object to create an executable that starts at `_start`;
it invokes `main()` and exits with its return value. It does not initialize the
C runtime, so programs using `io` or other C library functions must instead be
linked through the system C runtime using its normal `main()` entry point.
