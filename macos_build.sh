#!/usr/bin/env sh

set -e

WARNING_FLAGS='-Wno-unused-variable -Wno-unused-function'

mkdir -p build
clang code/ascii.c -g -Wall $WARNING_FLAGS -Werror -Wunused-label -o build/ascii
