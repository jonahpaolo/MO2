CXX      := g++
CXXFLAGS := -std=c++17 -O2 -Wall -Wextra -pthread -Isrc
LDFLAGS  := -static
SRCS     := $(wildcard src/*.cpp src/*/*.cpp)
TARGET   := csopesy

all: $(TARGET)

$(TARGET): $(SRCS)
	$(CXX) $(CXXFLAGS) $(SRCS) -o $@ $(LDFLAGS)

clean:
	rm -f $(TARGET) $(TARGET).exe

.PHONY: all clean
