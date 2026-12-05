
CXX = g++
CXXFLAGS = -std=c++17 -Wall -Wextra -O2

TARGET = build/pya

SOURCES = \
	src/main.cpp \
	src/lexer.cpp \
	src/parser.cpp \
	src/semantic.cpp \
	src/codegen.cpp

all:
	@mkdir -p build
	@$(CXX) $(CXXFLAGS) $(SOURCES) -o $(TARGET)

test: all
	@tmp=$$(mktemp -d); trap 'rm -rf "$$tmp"' EXIT; \
		$(TARGET) test/exponentiation.pya "$$tmp/exponentiation.asm" && \
		$(CXX) $(CXXFLAGS) test/exponentiation.cpp "$$tmp/exponentiation.o" -o "$$tmp/exponentiation" && \
		"$$tmp/exponentiation" && \
		$(TARGET) test/stdlib.pya "$$tmp/stdlib.asm" && \
		$(CXX) $(CXXFLAGS) test/stdlib.cpp "$$tmp/stdlib.o" -o "$$tmp/stdlib" && \
		printf 'Z' | "$$tmp/stdlib" && \
		$(TARGET) test/json_xml.pya "$$tmp/json_xml.asm" && \
		$(TARGET) test/web.pya "$$tmp/web.asm" && \
		$(CXX) $(CXXFLAGS) test/web.cpp "$$tmp/web.o" -o "$$tmp/web" && \
		"$$tmp/web" && \
		$(TARGET) test/graphics.pya "$$tmp/graphics.asm" && \
		$(CXX) $(CXXFLAGS) test/graphics.cpp "$$tmp/graphics.o" -o "$$tmp/graphics" && \
		"$$tmp/graphics"

install: all
	@install -m 755 build/pya /usr/local/bin/pya

clean:
	@rm -rf build
