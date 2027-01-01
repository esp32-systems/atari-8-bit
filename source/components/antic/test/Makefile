# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      Makefile
#       Purpose :   Tests ANTIC.
#       Date :      25th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************

test: build/antictest
	build/antictest

build/antictest: antictest.c $(wildcard ../src/*.[ch] ../include/*.h)
	mkdir -p build
	$(CC) -O2 -Wall -Werror -DRUNTIME -I../include -I../src -I../../../shared/systems/common/include -I../../gtia/include -o $@ antictest.c ../src/antic.c -lm

clean:
	rm -rf build

.PHONY: test clean
