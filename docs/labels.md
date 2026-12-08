# Labels and Goto Statements

PyA supports goto labels for low-level control flow, similar to C. Labels enable
direct jumps within functions, useful for complex control flow, error handling,
or state machines.

## Syntax

A label definition starts with the keyword `label`, followed by an identifier
and a colon:

```pya
label label_name:
```

A goto statement jumps to a label:

```pya
goto label_name
```

## Examples

### Simple Loop with Goto

```pya
def count_to_three() -> int:
    int x = 0
    label start:
    x = x + 1
    if x < 3:
        goto start
    return x
```

### Forward Jump (Skip Code)

```pya
def test_forward_jump() -> int:
    int result = 0
    goto skip
    result = 100  # This code is skipped
    label skip:
    result = result + 42
    return result
```

### Nested Loops

```pya
def nested_loop_with_goto() -> int:
    int i = 0
    int j = 0
    label outer:
    if i >= 2:
        goto end
    j = 0
    label inner:
    if j >= 3:
        goto next_i
    j = j + 1
    goto inner
    label next_i:
    i = i + 1
    goto outer
    label end:
    return i * 10 + j
```

### Error Handling Pattern

```pya
def find_first_negative(int a, int b, int c) -> int:
    if a < 0:
        goto found
    if b < 0:
        goto found
    if c < 0:
        goto found
    return -1
    label found:
    return 0
```

## Scoping

Labels are function-scoped. Each function has its own set of labels, and you
cannot jump between functions. All labels within a function must have unique
names.

## Code Generation

Labels are compiled directly to assembly labels prefixed with `.L` (e.g., `.Lstart:`),
and goto statements become unconditional jump instructions (`jmp`).
