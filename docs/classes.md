# Classes

Classes define an object layout and instance methods. Fields use the same
`name: type` form as structs. Methods use the usual function signature syntax;
the compiler supplies an implicit `self` parameter, whose type is a pointer to
the instance.

```pya
class Counter:
    value: int

    def init(int start) -> int:
        self.value = start
        return 0

    def add(int amount) -> int:
        self.value = self.value + amount
        return self.value

def run() -> int:
    Counter counter(5)
    counter.add(7)
    return counter.value
```

Declare a class variable as `ClassName variable` or
`ClassName variable(arguments)`. The compiler reserves and zeroes storage for
the instance, then calls its `init` method with those arguments, if one is
defined. The constructor's return value is ignored. A class without `init` has
an implicit zero-argument constructor; passing arguments to it is an error.

Call methods with `instance.method(arguments)` and access fields with
`instance.field`. Instances are stack-allocated local variables. Objects cannot
be copied or passed or returned by value; use pointers when a method needs to
refer to another instance. Methods support up to five explicit parameters
(the implicit `self` uses the sixth argument register). Inheritance, static
methods, and heap allocation are not currently supported.
