# Host-side checks. These use the normal host compiler, not devkitPPC.
#
#   make -C test          build and run the simulation tests
#   make -C test syntax   compile-check the GameCube sources against stub headers
#
# "syntax" only catches typos and type errors in OUR code against the API shapes
# in test/stubs/gccore.h, which are written from memory. The real check is a
# devkitPPC build.

CC ?= gcc
CFLAGS = -std=c99 -Wall -Wextra -O1 -g -I../src

all: sim_test
	./sim_test

sim_test: sim_test.c ../src/sim/sim.c ../src/sim/sim.h ../src/sim/vec.h
	$(CC) $(CFLAGS) -o $@ sim_test.c ../src/sim/sim.c -lm

syntax:
	$(CC) $(CFLAGS) -fsyntax-only -Istubs ../src/render.c
	$(CC) $(CFLAGS) -fsyntax-only -Istubs ../src/main.c
	$(CC) $(CFLAGS) -fsyntax-only -Istubs ../src/camera.c
	@echo "syntax OK"

clean:
	rm -f sim_test

.PHONY: all syntax clean
