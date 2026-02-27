# Lab 3 - File Chunking with SHA256 Hashing

- **Author:** Elijah Heimsoth
- **Course:** Network Programming 3762
- **Date:** 02-27-2026

## Overview

This lab implements a file chunking system that prepares large files for transmission in a future lab. The client reads all files from a user-specified directory, splits each file into fixed-size 500 KB chunks, and computes SHA256 hashes for both the individual chunks and the full files.

Each chunk is stored in a `CHUNKS` subdirectory using its SHA256 hash as the filename. The program outputs a JSON array describing each file: its name, size, number of chunks, the SHA256 hashes of each chunk, and the SHA256 hash of the entire file.

## Building

```bash
make            # Build the client
make clean      # Remove compiled binary
```

Compiled with `gcc -g -Wall` for debug symbols and all warnings enabled. Links against OpenSSL (`-lssl -lcrypto`) for SHA256 hashing.

**macOS note:** Use `make -f makefile-mac` to build on macOS, which adds Homebrew OpenSSL include and library paths.

## Running

```bash
./client <multicast_ip> <port> <directory_path>
```

Example:

```bash
./client 239.0.0.1 5000 FilesFor5462
```

- `multicast_ip` must be in the multicast range: 224.0.0.0–239.255.255.255
- `port` must be between 0 and 65535
- `directory_path` must be an existing directory containing files to process

The client creates a `CHUNKS` subdirectory inside the provided directory (if it does not already exist), processes all regular files, and outputs the JSON metadata to stdout.

## Output

### Console Progress

```
Processing: IstanbulStreet.jpeg (2926071 bytes)
Processing: SydneyBridge.jpeg (2572317 bytes)
Processing: Athens.jpeg (2513271 bytes)
...
```

### JSON Output

The program outputs a JSON array with one object per file:

```json
[{
    "fileName": "IstanbulStreet.jpeg",
    "fileSize": 2926071,
    "numberOfChunks": 6,
    "chunk_hashes": [
        "bebd0ecde7f12b83868c8b27c33c5bf3143d416b604e723da36a05600d60380b",
        "c7de16a35c39d72996de0c5a5635e40f482c90ff4840222fb4ec7283039a2705",
        "68afaefc4c1ecd59661e9d60632ca4f5b5171b52e998232aa8af7becb21543ee",
        "ea8516e6da94bdbcd39829e1b0f88ac48a6157b18d24f722238e71647ffe63d3",
        "1827f2e214540bbc5ac5c77945253d4235e397efcfe7796e20ee79be85068592",
        "762cc2436e96df53f9ff875a648d02d94da384633c2c0f3746528fe1426b9464"
    ],
    "fullFileHash": "dcd49bdac16c1eee2dfdf340067741f5256d8e15d5b26963ac3277358930c75e"
}]
```

### Chunk Files

Chunks are stored in `<directory_path>/CHUNKS/`, each named by its 64-character SHA256 hex hash:

```
FilesFor5462/CHUNKS/bebd0ecde7f12b83868c8b27c33c5bf3143d416b604e723da36a05600d60380b
FilesFor5462/CHUNKS/c7de16a35c39d72996de0c5a5635e40f482c90ff4840222fb4ec7283039a2705
...
```

## Design

### Client (`client.c`)

The client is the main entry point that orchestrates the chunking process:

| Function | Purpose |
|---|---|
| `main()` | Validates arguments via `validateArguments()`, creates the UDP socket (retained for future labs), creates the `CHUNKS` subdirectory with `mkdir()`, then iterates the directory with `opendir()`/`readdir()`. For each regular file, calls `processFile()` and collects the returned JSON objects into an array. Prints the final JSON array to stdout. |

### File Processing (`file_processing.c`)

The file processing module contains the core chunking and hashing logic:

| Function | Purpose |
|---|---|
| `processFile()` | Opens a file in binary mode, gets its size via `fstat()`, and initializes a full-file SHA256 context. Reads the file in 500 KB chunks in a loop: each chunk's bytes are fed to both the full-file SHA256 context and a per-chunk SHA256 computation. Each chunk is written to the `CHUNKS` directory using its hash as the filename. After all chunks are read, finalizes the full-file hash and returns a cJSON object with the file's metadata. |
| `computeSHA256()` | Wrapper around the OpenSSL EVP API that performs a complete SHA256 hash of a single buffer. Creates a digest context, initializes for SHA-256, feeds the data, finalizes, and returns the 32-byte hash. Returns 0 on success, -1 on error. |
| `hashToHex()` | Converts a 32-byte binary SHA256 hash into a 64-character lowercase hexadecimal string using `sprintf()` with `"%02x"` formatting. |

### Shared Utilities (`utils/utils.c`)

| Function | Purpose |
|---|---|
| `validateArguments()` | Validates command-line arguments: checks argument count (4 required), validates IPv4 address format via `inet_pton()`, verifies the address is in the multicast range (224.0.0.0–239.255.255.255), validates the port number (numeric, 0–65535), and confirms the directory path exists and is a directory via `stat()` and `S_ISDIR()`. Exits with an error message on any failure. |
| `setupSocket()` | Creates a UDP socket and configures the address structure. In server mode, sets `SO_REUSEADDR` and `SO_REUSEPORT`, binds to `INADDR_ANY`. In client mode, only sets family and port. |

### Dual SHA256 Context Strategy

Rather than reading each file twice (once for per-chunk hashes, once for the full-file hash), the program maintains two simultaneous SHA256 contexts during a single read pass. The full-file context accumulates all bytes across every chunk, while separate per-chunk contexts are created and finalized for each 500 KB block. This approach processes each file in a single pass for efficiency.

### Libraries

- **[cJSON](https://github.com/DaveGamble/cJSON)** — Lightweight JSON parser/generator for C. Used to build the output JSON array of file metadata objects.
- **[OpenSSL EVP API](https://www.openssl.org/)** — Provides the SHA256 hashing implementation via `EVP_DigestInit_ex()`, `EVP_DigestUpdate()`, and `EVP_DigestFinal_ex()`.

## Files

| File | Description |
|---|---|
| `client.c` | Main entry point: validates arguments, iterates directory, orchestrates file processing, outputs JSON |
| `file_processing.c` / `file_processing.h` | Core file chunking and SHA256 hashing logic |
| `cJSON.c` / `cJSON.h` | cJSON library for JSON serialization |
| `utils/utils.c` / `utils/utils.h` | Shared argument validation and socket setup utilities |
| `makefile` | Build configuration for Linux |
| `makefile-mac` | Build configuration for macOS (Homebrew OpenSSL paths) |
| `FilesFor5462/` | Test data directory containing sample image files |

## Due Date
[![Review Assignment Due Date](https://classroom.github.com/assets/deadline-readme-button-22041afd0340ce965d47ae6ef1cefeee28c7c493a6346c4f15d667ab976d596c.svg)](https://classroom.github.com/a/woLHBH6Y)
