/* ================================================================
 * client.c — File Chunking Client with SHA256 Hashing
 *
 * Author: Elijah Heimsoth
 * Date: 02-26-2026
 *
 * Reads a directory of files, breaks each into 500KB chunks,
 * computes SHA256 hashes for each chunk and the full file,
 * stores chunks in a CHUNKS/ subdirectory, and outputs a JSON
 * array describing each file's metadata.
 *
 * Usage: ./client <multicast_ip> <port> <directory_path>
 * Example: ./client 239.0.0.1 5000 /home/user/shared_files
 * ================================================================
 */

// C library headers
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <errno.h>

// POSIX/system headers
#include <unistd.h>
#include <sys/stat.h>
#include <dirent.h>

// Networking headers
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

// Project headers
#include "cJSON.h"
#include "utils/utils.h"
#include "file_processing.h"


/* ================================================================
 * main():
 * Main function and orchestrator for Client
 *
 * Flow:
 *  1. Validate arguments (IP (multicast range), port, directory path)
 *  2. Create socket and complete server address struct
 *  3. Create CHUNKS/ directory
 *  4. Open directory and iterate over regular files
 *  5. Process each file (chunk, hash, store)
 *  6. Print JSON array of file metadata to stdout
 *  7. Cleanup and exit
 * ================================================================ */
int main(int argc, char *argv[]) {
    int sd; // Socket descriptor
    struct sockaddr_in server_address; // Server address
    int portNumber; // Port number
    char *dirPath; // Directory path

    printf("========================SETUP========================\n");

    /*
     * Step 1: Validate arguments (IP, multicast range, port)
     *
     * validateArguments() checks argc, validates the IP format with
     * inet_pton(), verifies the multicast range, and parses the port.
     *
     * On success, the binary IP is written directly into
     * server_address.sin_addr, and the validated port number is
     * stored in portNumber.
     */
    validateArguments(argc, argv, &server_address.sin_addr, &portNumber, &dirPath);

    // Step 2: Create socket and complete server address struct
    setupSocket(&sd, portNumber, &server_address, MODE_CLIENT);
    printf("Socket created, server address set to %s:%d\n", argv[1], portNumber);
    printf("Directory: %s\n", dirPath);

    // Step 3: Create CHUNKS/ subdirectory inside the given directory
    char chunksDir[1024];
    snprintf(chunksDir, sizeof(chunksDir), "%s/CHUNKS", dirPath);

    // mkdir() returns -1 on error; EEXIST means it already exists (OK)
    if (mkdir(chunksDir, 0755) == -1 && errno != EEXIST) {
        perror("mkdir");
        printf("Error: Could not create CHUNKS directory: %s\n", chunksDir);
        close(sd);
        exit(1);
    }
    printf("CHUNKS directory: %s\n", chunksDir);

    printf("=====================================================\n\n");

    // Step 4: Open directory and iterate over files
    DIR *dir = opendir(dirPath);
    if (dir == NULL) {
        perror("opendir");
        printf("Error: Could not open directory: %s\n", dirPath);
        close(sd);
        exit(1);
    }

    // Create the JSON array that will hold all file objects
    cJSON *jsonArray = cJSON_CreateArray();

    struct dirent *entry;
    while ((entry = readdir(dir)) != NULL) {
        // Skip "." and ".." directory entries
        if (strcmp(entry->d_name, ".") == 0 ||
            strcmp(entry->d_name, "..") == 0) {
            continue;
        }

        // Build full path to the file
        char filePath[1024];
        snprintf(filePath, sizeof(filePath), "%s/%s", dirPath, entry->d_name);

        // Check if this entry is a regular file using stat()
        struct stat entryStat;
        if (stat(filePath, &entryStat) == -1) {
            perror("stat");
            printf("Error: Could not stat file: %s, skipping\n", entry->d_name);
            continue;
        }
        if (!S_ISREG(entryStat.st_mode)) {
            continue; // Skip directories, symlinks, etc.
        }

        printf("Processing: %s (%lld bytes)\n", entry->d_name, (long long)entryStat.st_size);

        // Process the file: chunk it, hash it, store chunks
        cJSON *fileObj = processFile(filePath, entry->d_name, chunksDir);
        if (fileObj != NULL) {
            cJSON_AddItemToArray(jsonArray, fileObj);
        }
    }

    closedir(dir);

    // Step 6: Print the JSON array to stdout
    char *jsonOutput = cJSON_Print(jsonArray);
    if (jsonOutput != NULL) {
        printf("\n%s\n", jsonOutput);
        cJSON_free(jsonOutput);
    }

    // Step 7: Cleanup
    cJSON_Delete(jsonArray);
    close(sd);
    return 0;
}
