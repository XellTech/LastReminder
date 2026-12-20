# LAST REMINDER / «ЭХО» — сборка под Linux.
# Требования: g++ (C++17), make, SDL2 (libsdl2-dev).
#
#   make            — собирает бинарник ./lastreminder
#   make selftest   — прогоняет самотесты игровых систем (без окна)
#   make run        — запуск из каталога репозитория
#   make install    — установка в /usr/local (бинарник + ассеты)
#   make clean
#
# Если SDL2 установлен в нестандартное место: make SDL_CFLAGS="-I..." SDL_LIBS="-L... -lSDL2"

CXX      ?= g++
CXXFLAGS ?= -O2 -std=c++17 -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers -fno-exceptions
LDFLAGS  ?=

SDL_CFLAGS ?= $(shell pkg-config --cflags sdl2 2>/dev/null || sdl2-config --cflags 2>/dev/null)
SDL_LIBS   ?= $(shell pkg-config --libs sdl2 2>/dev/null || sdl2-config --libs 2>/dev/null)

ifeq ($(strip $(SDL_CFLAGS)),)
$(warning SDL2 не найден через pkg-config/sdl2-config. Установите libsdl2-dev или задайте SDL_CFLAGS/SDL_LIBS.)
endif

SRCS := $(wildcard src/*.cpp)
OBJS := $(SRCS:src/%.cpp=build/%.o)
HDRS := $(wildcard src/*.h) third_party/stb/stb_truetype.h

TARGET := lastreminder

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CXX) $(LDFLAGS) -o $@ $(OBJS) $(SDL_LIBS) -lm -lpthread

build/%.o: src/%.cpp $(HDRS) | build
	$(CXX) $(CXXFLAGS) $(SDL_CFLAGS) -c $< -o $@

build:
	mkdir -p build

selftest: $(TARGET)
	./$(TARGET) --selftest

run: $(TARGET)
	./$(TARGET)

install: $(TARGET)
	install -d $(DESTDIR)/usr/local/bin $(DESTDIR)/usr/local/share/lastreminder/assets/fonts
	install -m 755 $(TARGET) $(DESTDIR)/usr/local/bin/lastreminder
	install -m 644 assets/fonts/*.ttf assets/fonts/*.txt $(DESTDIR)/usr/local/share/lastreminder/assets/fonts/

clean:
	rm -rf build $(TARGET)

.PHONY: all selftest run install clean
