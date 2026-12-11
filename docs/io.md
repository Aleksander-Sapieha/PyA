# Line input

`io.getln()` reads from standard input until a newline or end of file.
It returns a null-terminated string without the newline, including an empty
string for an empty line or end of file. The result remains valid until
`io.freeln(result)` is called; release each successful result once.

On allocation or read failure, `io.getln()` returns a null pointer. Check for
this before using the string. String equality compares contents, so use inline
assembly to test the pointer, as in [runtime.pya](../test/runtime.pya).
`io.freeln()` returns zero on success and a negative value on failure; it must
only be called with a successful result of `io.getln()`.
