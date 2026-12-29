CXX ?= c++
CLANG ?= clang
PYTHON ?= python3
CXXFLAGS ?= -O2
WARN = -Wall -Wextra -Wpedantic

BUILD = build/make
SOURCES = main.cpp platform.cpp lexer.cpp parser.cpp llvm.cpp
OBJECTS = $(SOURCES:%.cpp=$(BUILD)/%.o)

.PHONY: all clean test demo
all: buhaiolo

buhaiolo: $(OBJECTS)
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -o $@ $^

$(BUILD)/%.o: src/%.cpp src/buhaiolo.hpp | $(BUILD)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -std=c++17 $(WARN) -I$(BUILD) -c $< -o $@

$(BUILD)/main.o: $(BUILD)/runtime.inc
$(BUILD)/main.o $(BUILD)/platform.o: src/platform.hpp

$(BUILD)/runtime.inc: src/runtime.c Makefile | $(BUILD)
	od -An -v -tu1 $< | \
		awk '{ for (i=1; i<=NF; i++) printf "%d,", $$i; print "" }' > $@

$(BUILD):
	mkdir -p $(BUILD)

test: buhaiolo
	CLANG="$(CLANG)" $(PYTHON) tests/test.py ./buhaiolo

demo: buhaiolo
	CLANG="$(CLANG)" ./buhaiolo --gnamo esempi/cantucci.buh

clean:
	rm -rf build/make buhaiolo
