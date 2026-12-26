# Run from the root of a clean source checkout on an Apple Silicon Mac.
SHELL := /bin/bash
.PHONY: all deps client test guard package check
all: client

deps: build/.ready
build/.ready: deps.sh
	mkdir -p build
	cd build && nice -n 10 bash ../deps.sh
	touch $@

client: deps
	python3 -B client.py

guard:
	mkdir -p build
	clang -I. -O1 -g -fsanitize=address,undefined -Wall tests/guard.c -o build/test-guard
	build/test-guard

test: guard client
	python3 -B tests/test.py
	zsh tests/test-rail.zsh
	zsh tests/menu.zsh
	/usr/bin/python3 -B -c 'from pathlib import Path; compile(Path("launcher.py").read_text(), "launcher.py", "exec")'
	plutil -lint bundle/Info.plist
	zsh -n bundle/launch
	zsh -n scripts/package.zsh

package: client
	zsh scripts/package.zsh

check:
	python3 -B scripts/check-source.py
