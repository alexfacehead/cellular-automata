# Cellular Automata — build with `make`, run with `make run`.
# Needs a C++17 compiler and SFML 2 (macOS: brew install sfml@2,
# Debian/Ubuntu: sudo apt install libsfml-dev). ./run.sh sets that up for you.

APP      := cellular_automata
SOURCES  := $(wildcard src/*.cpp)
HEADERS  := $(wildcard src/*.h)
CXX      ?= c++
CXXFLAGS ?= -O2
CXXFLAGS += -std=c++17 -Wall -Wextra
LDLIBS   := -lsfml-graphics -lsfml-window -lsfml-system

UNAME := $(shell uname -s)
ifeq ($(UNAME),Darwin)
  # Homebrew keeps SFML 2 out of the default search path.
  SFML_PREFIX ?= $(shell brew --prefix sfml@2 2>/dev/null)
  ifneq ($(SFML_PREFIX),)
    CXXFLAGS += -I$(SFML_PREFIX)/include
    LDFLAGS  += -L$(SFML_PREFIX)/lib
  endif
  LDLIBS += -lobjc
  DEV_LIBS := -framework OpenGL
else
  DEV_LIBS := -lGL
endif

.PHONY: all run dev app clean

all: $(APP)

$(APP): $(SOURCES) $(HEADERS)
	$(CXX) $(CXXFLAGS) $(SOURCES) -o $@ $(LDFLAGS) $(LDLIBS)

run: $(APP)
	./$(APP)

# Developer build with scripted input and screenshots (see the end of src/App.cpp).
dev: $(SOURCES) $(HEADERS)
	$(CXX) $(CXXFLAGS) -DCA_DEVTOOLS -DGL_SILENCE_DEPRECATION $(SOURCES) -o $(APP)_dev $(LDFLAGS) $(LDLIBS) $(DEV_LIBS)

# Double-clickable macOS app and disk image.
app:
	./build_release.sh

clean:
	rm -f $(APP) $(APP)_dev
