[![Review Assignment Due Date](https://classroom.github.com/assets/deadline-readme-button-22041afd0340ce965d47ae6ef1cefeee28c7c493a6346c4f15d667ab976d596c.svg)](https://classroom.github.com/a/l9Jxgebc)

# Course Project: Distributed Storage System

[![Review Assignment Due Date](https://classroom.github.com/assets/deadline-readme-button-22041afd0340ce965d47ae6ef1cefeee28c7c493a6346c4f15d667ab976d596c.svg)](https://classroom.github.com/a/l9Jxgebc)

## Table of Contents

- [Project Overview](#project-overview)
- [Features](#features)
- [Architecture](#architecture)
- [Installation](#installation)
- [Usage](#usage)
- [Members](#members)
- [License](#license)

## Project Overview

This project implements a **Distributed Storage System** comprising a **Naming Server** and multiple **Storage Servers**. The system allows clients to perform file operations such as create, write, delete, and retrieve metadata across distributed storage nodes.

## Features

- **Naming Server**:
  - Manages file metadata and directory structures.
  - Handles client and storage server registrations.
  - Facilitates file operations by coordinating with storage servers.

- **Storage Server**:
  - Stores files and directories.
  - Communicates with the naming server for metadata synchronization.
  - Handles client requests for file operations.

- **Watchdog Mechanism**:
  - Ensures active communication between storage servers and the naming server.
  - Detects and handles server failures gracefully.

## Architecture

The system consists of the following components:

1. **Naming Server (`naming-server/`)**
   - Manages the overall file system metadata.
   - Keeps track of active storage servers and their storage capacities.
   - Handles client requests by directing them to appropriate storage servers.

2. **Storage Server (`storage-server/`)**
   - Stores and manages actual file data.
   - Communicates with the naming server to update metadata and report status.
   - Provides APIs for clients to perform file operations.

3. **Client (`client/`)**
   - Interfaces with the naming server to perform file operations.
   - Abstracts the complexity of distributed storage from the end-user.

## Installation

### Prerequisites

- **Operating System**: macOS
- **Compiler**: GCC or Clang
- **Libraries**:
  - `pthread` for multithreading
  - Standard C libraries

### Steps

1. **Clone the Repository**

   ```bash
   git clone 
   https://github.com/OSN-Monsoon-2024/course-project-team_38.git
   ```

2. **Build the Naming Server**

    ```bash
    cd naming-server
    make
    ```

3. **Build the Client**

    ```bash
    cd ../client
    make
    ```

4. **Build the Storage server**

    ```bash
    cd ../storage_server
    make
    ```

## Usage

**Starting the Naming Server**
```./naming_server```

**Starting a Storage Server**
```./storage_server [FLAGS]```

- auto, default, debug
  - auto -> port finding
  - default -> ip and storage directory
  - debug -> debug

**Running the Client**
```./client```

***COMMANDS***

- CREATE: Create a new file or directory.
  - Usage: ```CREATE <PATH_NAME>```
- WRITE: Write data to a file.
  - Usage: ```WRITE <PATH_NAME>```
- READ: Read data from a file
  - Usage: ```READ <PATH_NAME>```
- DELETE: Delete a file or directory.
  - Usage: ```DELETE <PATH_NAME>```
- INFO: Retrieve metadata of a file or directory.
  - Usage: ```INFO <PATH_NAME>```
- LIST: List contents of a directory.
  - Usage: ```LIST```
- STREAM: Stream data on client
  - Usage: ```STREAM <PATH_NAME>```

- COPY: Copy data from one location to other
  - Usage: ```COPY <SRC_PATH> <DEST_PATH>```



## License

This project is licensed under the MIT License.

2024 - Distributed Storage System
Team 38
