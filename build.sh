#!/bin/sh

set -xe

CC=gcc
CFLAGS=(-g -Wall -Wextra -Werror)
SRC=main.c
EXE=main

$CC -o $EXE $SRC ${CFLAGS[@]}
