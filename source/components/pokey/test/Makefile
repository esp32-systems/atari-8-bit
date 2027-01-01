# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      Makefile
#       Purpose :   Tests POKEY.
#       Date :      25th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************

test: build/pokeytest
	build/pokeytest

build/pokeytest: pokeytest.c $(wildcard ../src/*.[ch] ../include/*.h)
	mkdir -p build
	$(CC) -O2 -Wall -Werror -DRUNTIME -I../include -I../src -I../../../shared/systems/common/include -o $@ pokeytest.c ../src/pokey.c ../src/pokey_sound.c -lm

clean:
	rm -rf build

.PHONY: test clean
