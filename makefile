
CXX = g++
CXXFLAGS = -std=c++26 -Wall -Wextra -O2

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

test-classes: all
	@tmp=$$(mktemp -d); trap 'rm -rf "$$tmp"' EXIT; \
		$(TARGET) test/classes.pya "$$tmp/classes.asm" && \
		$(CXX) $(CXXFLAGS) test/classes.cpp "$$tmp/classes.o" -o "$$tmp/classes" && \
		"$$tmp/classes"

test-io: all
	@tmp=$$(mktemp -d); trap 'rm -rf "$$tmp"' EXIT; \
		$(TARGET) test/io.pya "$$tmp/io.asm" && \
		$(CXX) $(CXXFLAGS) test/io.cpp "$$tmp/io.o" -o "$$tmp/io" && \
		"$$tmp/io"

install: all
	@install -d $(DESTDIR)$(PREFIX)/bin $(DESTDIR)$(PYA_STDLIB_DIR)/stdlib
	@install -m 755 $(TARGET) $(DESTDIR)$(PREFIX)/bin/pya
	@install -m 644 stdlib/*.pya $(DESTDIR)$(PYA_STDLIB_DIR)/stdlib

clean:
	@rm -rf build
