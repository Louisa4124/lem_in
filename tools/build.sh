#!/bin/sh
# Build the optimised and the sanitizer binaries used by tools/run_all.py:
# build/lem_in_opt and build/lem_in_asan. Run from the repository root.
set -e
make -sC libft
make NAME=build/lem_in_opt OBJ_D=build/obj-opt \
	CFLAGS="-Wall -Wextra -O2 -g"
make NAME=build/lem_in_asan OBJ_D=build/obj-asan \
	CFLAGS="-Wall -Wextra -O1 -g -fno-omit-frame-pointer -fsanitize=address,undefined"
