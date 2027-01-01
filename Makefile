CXX ?= g++
PREFIX ?= $(HOME)/.local
PKGS := Qt6Widgets Qt6Network Qt6Svg libssh libcrypto
CPPFLAGS += -Isrc -DWITH_SERVER $(shell pkg-config --cflags $(PKGS))
CXXFLAGS ?= -O2 -g
CXXFLAGS += -std=c++20 -Wall -Wextra -fPIC -pthread -MMD -MP
LDLIBS += $(shell pkg-config --libs $(PKGS)) -pthread
CORE := build/firewall.o build/server.o build/share.o
APP := build/lantern-share
RCC ?= $(shell pkg-config --variable=libexecdir Qt6Core)/rcc

.PHONY: all clean install test
all: $(APP)

build:
	mkdir -p build

build/%.o: src/%.cpp | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@

build/resources.cpp: assets/assets.qrc $(wildcard assets/*.svg) | build
	$(RCC) $< -o $@

build/resources.o: build/resources.cpp
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@

$(APP): $(CORE) build/main.o build/window.o build/resources.o
	$(CXX) $(LDFLAGS) $^ $(LDLIBS) -o $@

build/fixture: tests/fixture.cpp $(CORE)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $< $(CORE) $(LDFLAGS) $(LDLIBS) -o $@

test: build/fixture build/ui
	QT_QPA_PLATFORM=offscreen timeout 15 build/ui
	python3 tests/integration.py

install: $(APP)
	install -Dm755 $(APP) $(DESTDIR)$(PREFIX)/bin/lantern-share
	install -Dm644 assets/lantern-share.svg $(DESTDIR)$(PREFIX)/share/icons/hicolor/scalable/apps/lantern-share.svg
	install -Dm644 assets/lantern-share.desktop $(DESTDIR)$(PREFIX)/share/applications/lantern-share.desktop

clean:
	$(RM) -r build

-include $(wildcard build/*.d)

build/ui: tests/ui.cpp $(CORE) build/window.o build/resources.o
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $< $(CORE) build/window.o build/resources.o $(LDFLAGS) $(LDLIBS) -o $@

.PHONY: screenshots
screenshots: build/ui
	mkdir -p docs
	QT_QPA_PLATFORM=offscreen build/ui docs/folders.png
	QT_QPA_PLATFORM=offscreen build/ui docs/folders-dark.png dark
	QT_QPA_PLATFORM=offscreen build/ui build/empty.png
