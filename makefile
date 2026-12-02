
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

install: all
	@install -m 755 build/pya /usr/local/bin/pya

clean:
	@rm -rf build
