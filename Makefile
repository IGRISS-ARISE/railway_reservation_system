CXX      := g++
CXXFLAGS := -std=c++17 -O2 -Wall -Wextra
TARGET   := railway

ifeq ($(OS),Windows_NT)
    EXE := $(TARGET).exe
    RM  := cmd /C del /Q
else
    EXE := $(TARGET)
    RM  := rm -f
endif

all: $(EXE)

$(EXE): main.cpp *.hpp
	$(CXX) $(CXXFLAGS) main.cpp -o $(EXE)

run: $(EXE)
	./$(EXE)

clean:
	$(RM) $(EXE)

.PHONY: all run clean
