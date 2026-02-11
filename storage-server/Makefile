# Makefile for Storage Server

CC = gcc
CFLAGS = -pthread -g # -Wall -Wextra
SRCS = ss.c ../common/common.c
TARGET = storage_server

.PHONY: all build run clean

all: build

build: $(SRCS)
	$(CC) $(CFLAGS) $(SRCS) -o $(TARGET)

run: build
	./$(TARGET) [FLAGS]

clean:
	rm -f $(TARGET)