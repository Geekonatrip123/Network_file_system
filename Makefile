# Makefile for Distributed Storage System

.PHONY: all build-naming build-storage build-client clean run-naming run-storage run-client

# Build all components
all: build-naming build-storage build-client

# Build Naming Server
build-naming:
    $(MAKE) -C naming-server

# Build Storage Server
build-storage:
    $(MAKE) -C storage-server

# Build Client
build-client:
    $(MAKE) -C client

# Clean all builds
clean:
    $(MAKE) -C naming-server clean
    $(MAKE) -C storage-server clean
    $(MAKE) -C client clean

# Run Naming Server
run-naming:
    ./naming-server/naming_server

# Run Storage Server with flags
run-storage:
    ./storage-server/storage_server --storage-dir /path/to/storage --naming-server-ip <IP> --naming-server-port <PORT>

# Run Client
run-client:
    ./client/client

