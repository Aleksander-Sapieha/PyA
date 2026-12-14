# PyA Application Binary Interface (ABI)

## Overview

PyA is a compiled language that targets the x86-64 architecture on Linux systems. The PyA compiler generates object files (`.o`) through a multi-stage process: source code → assembly (NASM) → object files (ELF64) → executables. This document describes the binary interface and conventions used when creating `.o` files.

## Compilation Pipeline

### Stage 1: Lexical Analysis and Parsing
The PyA compiler reads `.pya` source files and performs:
- **Lexer**: Tokenizes the input stream
- **Parser**: Builds an Abstract Syntax Tree (AST)
- **Import Resolution**: Loads referenced modules from local paths or standard library

### Stage 2: Semantic Analysis
- Type checking and validation
- Symbol resolution
- Semantic error detection

### Stage 3: Code Generation
The `CodeGenerator` class produces x86-64 NASM assembly:
- Function prologs and epilogs
- Stack frame management
- Register allocation and calling conventions
- Inline C block integration

### Stage 4: Assembly
NASM (`nasm -f elf64`) converts assembly to ELF64 object files:
```bash
nasm -f elf64 -o output.o output.asm
```

### Stage 5: Linking (if needed)
If inline C blocks are present:
- C blocks are compiled separately with `gcc -c`
- Object files are merged using `ld -r` (relocatable linking)
- Temporary files are cleaned up

## Object File Format

PyA generates ELF64 object files following the x86-64 System V ABI for Linux.

### File Structure
```
ELF Header
├── Program Headers (optional in .o files)
├── Section Headers
└── Sections
    ├── .text (executable code)
    ├── .data (initialized data)
    ├── .bss (uninitialized data)
    ├── .strtab (string table)
    ├── .symtab (symbol table)
    └── .rel.text (relocations for .text section)
```

## Calling Convention (x86-64 System V AMD64 ABI)

### Function Entry/Exit

PyA generates function prologues following System V ABI conventions:

```asm
push rbp              ; Save old base pointer
mov rbp, rsp          ; Establish new base pointer
sub rsp, stack_size   ; Allocate local variables
```

Function epilogues:
```asm
mov rsp, rbp          ; Deallocate locals
pop rbp               ; Restore old base pointer
ret                   ; Return to caller
```

### Register Usage

**Caller-saved (volatile)**: `rax`, `rcx`, `rdx`, `rsi`, `rdi`, `r8-r11`
- Caller must preserve these if needed across function calls
- Used for temporary values and intermediate results

**Callee-saved (preserved)**: `rbx`, `rsp`, `rbp`, `r12-r15`
- Functions must save and restore these if used
- PyA preserves `rbp` through prologue/epilogue

**Special registers**:
- `rsp`: Stack pointer (automatically managed)
- `rbp`: Base pointer (frame pointer for local variable access)
- `rax`/`rdx`: Return value (integer/pointer or 128-bit with rdx:rax)

### Argument Passing

Arguments are passed in registers following the System V AMD64 ABI:

| Argument | Register |
|----------|----------|
| 1st (integer/pointer) | `rdi` |
| 2nd (integer/pointer) | `rsi` |
| 3rd (integer/pointer) | `rdx` |
| 4th (integer/pointer) | `rcx` |
| 5th (integer/pointer) | `r8` |
| 6th (integer/pointer) | `r9` |
| 7th+ | Stack (passed right-to-left) |

### Return Values

| Type | Register |
|------|----------|
| Integer (up to 64-bit) | `rax` |
| 128-bit integer | `rdx:rax` (high:low) |
| Pointer | `rax` |
| Void | No value returned |

## Symbol Resolution

### Symbol Table Entries

The PyA compiler generates symbols in the object file for:

1. **Global Functions**: `function_name`
   - Type: STT_FUNC (function symbol)
   - Binding: STB_GLOBAL (globally visible)
   - Section: .text (unless external)

2. **External Functions**: Referenced from other modules
   - Type: STT_FUNC
   - Binding: STB_GLOBAL
   - Section: SHN_UNDEF (undefined, resolved at link-time)

3. **External Variables**: Module-level data
   - Type: STT_OBJECT
   - Binding: STB_GLOBAL
   - Section: .data or .bss

4. **Static/Local Symbols**: Function-local or file-local scope
   - Binding: STB_LOCAL
   - Visibility: STV_HIDDEN (not exported)

### Symbol Naming

PyA uses straightforward symbol names:
- **Functions**: `function_name` (no mangling for simple cases)
- **Methods**: Generated as `ClassName_method_name` (single-level, no namespace mangling)
- **External C functions**: Names as declared (compatible with C symbol naming)

## Relocations

Object files contain relocations for unresolved references. The linker processes these to produce final executables.

### Relocation Types (x86-64)

| Type | Name | Description |
|------|------|-------------|
| R_X86_64_64 | Direct 64-bit reference | 64-bit absolute address |
| R_X86_64_PC32 | PC-relative 32-bit | 32-bit offset from instruction |
| R_X86_64_PLT32 | PLT entry reference | For external function calls |
| R_X86_64_GOT32 | Global Offset Table | For position-independent code |

### Common Relocation Scenarios

**External function call**:
```asm
call external_function    ; Generates R_X86_64_PLT32 relocation
```

**Global variable reference**:
```asm
mov rax, [global_var]     ; Generates R_X86_64_64 relocation
```

**Position-independent code**:
```asm
mov rax, [rel global_var] ; Uses RIP-relative addressing
```

## Data Layout

### Stack Layout

For a function with local variables, the stack frame looks like:

```
higher addresses
│
├─ [rbp + 8]     ← Return address (pushed by call)
├─ [rbp]         ← Saved old RBP
├─ [rbp - 8]     ← Local variable 1 (8 bytes)
├─ [rbp - 16]    ← Local variable 2 (8 bytes)
│
└─ [rsp]         ← Current stack pointer
lower addresses
```

Variables are accessed via `[rbp - offset]` addressing mode.

### Type Layout

#### Primitive Types
| Type | Size | Alignment |
|------|------|-----------|
| `int` | 8 bytes | 8 bytes |
| `bool` | 1 byte | 1 byte |
| Pointer | 8 bytes | 8 bytes |

Use `typedef` with `=` to define an alias. For example, the standard
library's `stdlib/int.pya` defines `typedef uint = unsigned int`. Import it
to use `uint` for unsigned integer variables, parameters, and return types.

#### Struct Layout
Structs follow System V AMD64 ABI alignment rules:
- Each member is aligned to its own size (up to 8 bytes)
- Struct size is rounded up to the largest member alignment
- No reordering of members

Example:
```c
struct Example {
    byte a;      // 1 byte,  offset 0
    // 7 bytes padding
    long b;      // 8 bytes, offset 8
    // Total: 16 bytes, 8-byte aligned
}
```

## Sections

### .text Section
- Contains executable code
- Marked as `SHF_ALLOC | SHF_EXECINSTR`
- Relocated by linker using PC-relative references where possible

### .data Section
- Contains initialized global data
- Marked as `SHF_ALLOC | SHF_WRITE`
- Addresses are fixed at load time

### .bss Section
- Contains uninitialized global data (zero-initialized at runtime)
- Marked as `SHF_ALLOC | SHF_WRITE`
- Does not occupy space in object file (only metadata)

### .rodata Section
- Read-only data (string literals, constants)
- Marked as `SHF_ALLOC` (but NOT `SHF_WRITE`)
- Typically placed in read-only memory segment

### .strtab Section
- String table: null-terminated strings for symbol names
- Linked by all symbol table entries

### .symtab Section
- Symbol table entries (64 bytes each in ELF64)
- Entry 0 is always undefined/null
- Entries reference .strtab for name strings

### .rel.text Section
- Relocations for .text section
- Each entry specifies offset, type, and symbol

## Inline C Integration

PyA supports inline C blocks that are compiled separately and merged into the final object file.

### Compilation Process

1. **C Block Extraction**: Identified during code generation
2. **Source Generation**: Each block written to `name.inline_c_N.c`
3. **Compilation**: `gcc -std=c11 -fPIC -c` produces `name.inline_c_N.o`
4. **Merging**: `ld -r` combines all object files
5. **Cleanup**: Temporary files removed

Example generated C source:
```c
void inline_function_name(void)
{
    // User C code here
}
```

### Symbol Interaction

- Inline C functions are linked as GLOBAL symbols in the merged object
- PyA-generated assembly can call inline C functions via PLT relocations
- Inline C functions can access global variables through normal relocations

## External Function Declarations

PyA's `extern` keyword declares external functions that will be resolved at link time.

### Declaration in PyA
```pya
extern def puts(str) -> int
extern def malloc(int) -> ptr
```

### Generated Assembly
```asm
extern puts
extern malloc
...
call puts          ; R_X86_64_PLT32 relocation
```

### Symbol Table Entry
```
[symbol]        VALUE TYPE   BIND   VIS   SECTION
puts            0     FUNC   GLOBAL DEFAULT UNDEF
```

## Position-Independent Code (PIC)

While not required, PyA can generate PIC using RIP-relative addressing:

```asm
mov rax, [rel global_variable]  ; RIP-relative load
lea rax, [rel function_name]    ; RIP-relative address
```

This enables:
- Shared library creation (`.so`)
- Address Space Layout Randomization (ASLR)
- Code placement at any address

## Compilation Example

### Source Code
```pya
extern def puts(str) -> int

def greet(name: str) -> int:
    return puts(name)

def main() -> int:
    return greet("Hello")
```

### Generated Assembly (excerpt)
```asm
greet:
    push rbp
    mov rbp, rsp
    mov rdi, [rbp + 16]      ; arg: name
    call puts                ; External call (PLT relocation)
    mov rax, [rbp - 8]       ; Load return value
    mov rsp, rbp
    pop rbp
    ret

main:
    push rbp
    mov rbp, rsp
    sub rsp, 16              ; Local variables
    lea rsi, [rel str_0]     ; String address (RIP-relative)
    mov rdi, rsi
    call greet
    mov rsp, rbp
    pop rbp
    ret
```

### Object File Output
```
$ nasm -f elf64 -o program.o program.asm
$ readelf -s program.o

Symbol table '.symtab' contains 5 entries:
   Num:    Value          Size Type    Bind   Vis      Ndx Name
     0: 0000000000000000     0 NOTYPE  LOCAL  DEFAULT  UND 
     1: 0000000000000000     0 FUNC    GLOBAL DEFAULT  UND puts
     2: 0000000000000000    20 FUNC    GLOBAL DEFAULT    1 greet
     3: 0000000000000000    15 FUNC    GLOBAL DEFAULT    1 main
     4: 0000000000000000     0 NOTYPE  LOCAL  DEFAULT    3 str_0
```

## Linking and Executable Creation

### Static Linking
```bash
# Single object file with start.asm
gcc -o program program.o stdlib/start.o

# Or with multiple objects
ld -o program -dynamic-linker /lib64/ld-linux-x86-64.so.2 \
    /lib64/crt1.o /lib64/crti.o \
    program.o stdlib/start.o \
    /lib64/libc.so.6 \
    /lib64/crtn.o
```

### With External Libraries
```bash
# JSON library
gcc -o program program.o -ljson-c

# Web (curl) support
gcc -o program program.o -lcurl

# Graphics (SDL2)
gcc -o program program.o -lSDL2
```

## Debugging Information

The current PyA compiler does not generate DWARF debug information in object files. For debugging, users must:
- Review generated assembly
- Add manual debugging output calls
- Use external debugging tools to analyze object structure with `readelf` or `objdump`

Future versions may support debug symbol generation with `-g` flag.

## Validation and Tools

### Inspecting Object Files

**List all sections**:
```bash
readelf -S program.o
```

**Examine symbol table**:
```bash
readelf -s program.o
```

**View relocations**:
```bash
readelf -r program.o
```

**Disassemble code**:
```bash
objdump -d program.o
```

**Show all details**:
```bash
objdump -D program.o
```

## Performance Considerations

### Code Generation
- **Register allocation**: Stack-based local variables reduce register pressure
- **Function calls**: PLT trampolines may add overhead for external calls
- **Inlining**: Inline C functions avoid function call overhead
- **Relocations**: PC-relative addressing (RIP-based) preferred for position independence

### Memory Layout
- **Stack alignment**: 16-byte alignment maintained for compatibility
- **Data alignment**: Natural alignment (up to 8 bytes for primitive types)
- **Padding**: Automatically inserted to maintain alignment

## Compatibility and Standards

PyA object files follow these standards:

1. **ELF64 Format**: Executable and Linkable Format, 64-bit variant
2. **x86-64 Architecture**: 64-bit x86 instruction set
3. **System V AMD64 ABI**: Application Binary Interface for x86-64 Linux
4. **Linux x86-64 Conventions**: Specific to Linux kernel and GNU toolchain

Object files are compatible with:
- GNU linkers (`ld`, `gold`)
- C/C++ object files (via extern declarations)
- Standard system libraries (`libc`, `libm`, etc.)
- Third-party libraries compiled for x86-64 Linux

## Summary

PyA creates `.o` files through a well-defined pipeline:

1. **Source** (.pya) → **Tokens** → **AST** → **Semantic Check**
2. **Code Generation** → **Assembly** (.asm)
3. **Assembly** → **Object File** (.o) using NASM
4. **Optional C Merging**: Inline C blocks compiled and linked with `ld -r`
5. **Final Object**: ELF64 format ready for further linking

The resulting object files respect x86-64 System V ABI conventions, enabling seamless interoperability with C libraries, system calls, and other x86-64 compiled code on Linux systems.
