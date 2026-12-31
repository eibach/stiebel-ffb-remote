# Tests that run on a PC, without any hardware or the private configuration.
CXXFLAGS = -std=c++17 -Wall -Wextra -O1
INCLUDES = -Itests/stubs -Ifirmware/include
SOURCES  = $(wildcard firmware/src/* firmware/include/* tests/stubs/* tests/stubs/Fonts/*)
RTL_433 ?= rtl_433

.PHONY: test decoder-test check hooks clean

test: build/test_button build/test_ui
	build/test_button
	build/test_ui
	python3 tests/test_check_private.py

# needs an rtl_433 with our decoder: make decoder-test RTL_433=path/to/rtl_433
decoder-test: build/pulses
	python3 tests/test_decoder.py build/pulses $(RTL_433)

# looks for private remote IDs in git
check:
	python3 tools/check_private.py

# runs that check before every commit and push
hooks:
	git config core.hooksPath .githooks

build/%: tests/%.cpp $(SOURCES)
	@mkdir -p build
	$(CXX) $(CXXFLAGS) $(INCLUDES) -o $@ $<

clean:
	rm -rf build
