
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
	mkdir -p build
	$(CXX) $(CXXFLAGS) $(SOURCES) -o $(TARGET)

clean:
	rm -rf build
