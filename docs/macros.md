# Macros

PyA supports C-style preprocessor-style text macros in source files.

## Object-like macros

Use `#define` followed by a name and optional replacement text:

```pya
#define BUFFER_SIZE 1024

def main() -> int:
    int size = BUFFER_SIZE
    return size
```

Macro names expand in source code outside strings and comments.

## Function-like macros

Function-like macros accept comma-separated parameters:

```pya
#define MAX(a, b) a > b
#define TWICE(x) x + x
```

Use them with arguments as normal function syntax:

```pya
if MAX(left, right):
    int value = TWICE(left)
```

## Undefining macros

Remove a previously defined macro with `#undef`:

```pya
#define TEMP 10
#undef TEMP
```

## Conditional compilation

Use `#ifdef` and `#ifndef` to compile source only when a macro is defined or
not defined. Every conditional block ends with `#endif`; `#else` is optional.

```pya
#define DEBUG

#ifdef DEBUG
def debug_enabled() -> int:
    return 1
#else
def debug_enabled() -> int:
    return 0
#endif

#ifndef RELEASE
int mode = 1
#endif
```
