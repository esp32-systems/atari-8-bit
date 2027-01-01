# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      Makefile
#       Purpose :   Tests the GTIA.
#       Date :      25th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************

test: build/gtiatest
	build/gtiatest

build/gtiatest: gtiatest.c $(wildcard ../src/*.[ch] ../include/*.h)
	mkdir -p build
	$(CC) -O2 -Wall -Werror -DRUNTIME -I../include -I../src -I../../../shared/systems/common/include -o $@ gtiatest.c ../src/gtia.c -lm

clean:
	rm -rf build

.PHONY: test clean
