
CXX = g++
CXXFLAGS = -std=c++17 -Wall -Wextra -O2

PREFIX ?= /usr/local
PYA_STDLIB_DIR = $(PREFIX)/lib/pya

TARGET = build/pya

SOURCES = \
	src/main.cpp \
	src/lexer.cpp \
	src/parser.cpp \
	src/semantic.cpp \
	src/codegen.cpp

all:
	@mkdir -p build
	@$(CXX) $(CXXFLAGS) -DPYA_STDLIB_DIR='"$(PYA_STDLIB_DIR)"' $(SOURCES) -o $(TARGET)

test: all
	@tmp=$$(mktemp -d); trap 'rm -rf "$$tmp"' EXIT; \
		$(TARGET) test/exponentiation.pya "$$tmp/exponentiation.asm" && \
		$(CXX) $(CXXFLAGS) test/exponentiation.cpp "$$tmp/exponentiation.o" -o "$$tmp/exponentiation" && \
		"$$tmp/exponentiation" && \
		$(TARGET) test/stdlib.pya "$$tmp/stdlib.asm" && \
		$(CXX) $(CXXFLAGS) test/stdlib.cpp "$$tmp/stdlib.o" -o "$$tmp/stdlib" && \
		printf 'Z' | "$$tmp/stdlib" && \
		$(TARGET) test/stdlib_standalone.pya "$$tmp/stdlib-standalone.asm" && \
		nasm -f elf64 -o "$$tmp/start.o" stdlib/start.asm && \
		ld -e _start -o "$$tmp/stdlib-standalone" "$$tmp/start.o" "$$tmp/stdlib-standalone.o" && \
		output=$$(printf 'Z' | "$$tmp/stdlib-standalone") && \
		test "$$output" = "ZPyA standard library" && \
		$(TARGET) test/json_xml.pya "$$tmp/json_xml.asm" && \
		$(TARGET) test/web.pya "$$tmp/web.asm" && \
		$(CXX) $(CXXFLAGS) test/web.cpp "$$tmp/web.o" -o "$$tmp/web" && \
		"$$tmp/web" && \
		$(TARGET) test/graphics.pya "$$tmp/graphics.asm" && \
		$(CXX) $(CXXFLAGS) test/graphics.cpp "$$tmp/graphics.o" -o "$$tmp/graphics" && \
		"$$tmp/graphics" && \
		$(MAKE) PREFIX="$$tmp/prefix" install && \
		mkdir -p "$$tmp/project" && \
		printf 'import "stdlib/io.pya"\n\ndef main() -> int:\n    return io.putchar(65)\n' > "$$tmp/project/main.pya" && \
		"$$tmp/prefix/bin/pya" "$$tmp/project/main.pya" "$$tmp/project/main.asm" && \
		test -f "$$tmp/project/main.o"

test-classes: all
	@tmp=$$(mktemp -d); trap 'rm -rf "$$tmp"' EXIT; \
		$(TARGET) test/classes.pya "$$tmp/classes.asm" && \
		$(CXX) $(CXXFLAGS) test/classes.cpp "$$tmp/classes.o" -o "$$tmp/classes" && \
		"$$tmp/classes"

install: all
	@install -d $(DESTDIR)$(PREFIX)/bin $(DESTDIR)$(PYA_STDLIB_DIR)/stdlib
	@install -m 755 $(TARGET) $(DESTDIR)$(PREFIX)/bin/pya
	@install -m 644 stdlib/*.pya stdlib/start.asm $(DESTDIR)$(PYA_STDLIB_DIR)/stdlib

clean:
	@rm -rf build
