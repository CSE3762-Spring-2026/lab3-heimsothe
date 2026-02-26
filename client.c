/* ================================================================
 * client.c — UDP Client for JSON Object Transmission
 * 
 * Author: Elijah Heimsoth
 * Date: 02-13-2026
 *
 * Reads a custom data file containing key:value pairs, constructs
 * JSON objects using the cJSON library, serializes them to JSON
 * strings, and sends them to a UDP multicast group.
 *
 * Usage: ./client <multicast_ip> <port>
 * Example: ./client 239.0.0.1 5000
 * ================================================================
 */

// C library headers
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include <unistd.h>
#include <errno.h>

// OpenSSL headers
#include <openssl/evp.h>

// Networking headers
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

// cJSON library
#include "cJSON.h"

// Shared utilities
#include "utils/utils.h"

// Constants
#define MAX_TOKEN 1024 // Maximum bytes for a single key or value token during parsing.
#define SHA256_DIGEST_LENGTH 32
#define SHA256_HEX_LENGTH 65 // 64 hex chars + null terminator

// Function prototypes
/* ================================================================
 * hashToHex():
 * Converts a binary SHA256 hash (32 bytes) into a lowercase
 * hexadecimal string (64 characters + null terminator).
 *
 * Parameters:
 *   hash    - 32-byte binary hash from EVP_DigestFinal_ex()
 *   hexStr  - output buffer, must be at least 65 bytes
 * ================================================================ */
void hashToHex(const unsigned char *hash, char *hexStr);

/* ================================================================
 * computeSHA256
 * Computes the SHA256 hash of a buffer using the OpenSSL EVP API.
 * 
 * This wraps the three-step EVP digest process:
 *   1. EVP_DigestInit_ex()  — initialize context for SHA-256
 *   2. EVP_DigestUpdate()   — feed data into the hash
 *   3. EVP_DigestFinal_ex() — finalize and retrieve the hash
 * 
 * Parameters:
 *   buffer     - data to hash
 *   bufferSize - number of bytes in buffer
 *   hash       - output buffer for 32-byte binary hash
 * 
 * Returns: 0 on success, -1 on error
 * ================================================================ */
int computeSHA256(const unsigned char *buffer, size_t bufferSize,
                  unsigned char *hash);
/* ================================================================
 * openFile():
 * Prompts the user for a filename and returns an open FILE pointer.
 * Re-prompts on invalid filenames.
 * ================================================================ */
FILE *openFile();

/* ================================================================
 * parseLine():
 * Parses a line of space-separated key:value pairs into a cJSON object.
 * Returns NULL for empty/invalid lines.
 * Any error on the line discards the entire line.
 * ================================================================ */
cJSON *parseLine(const char *line);

/* ================================================================
 * rtrim():
 * Strips trailing whitespace (including newline) from a string.
 * Used by openFile() to clean fgets() input.
 * ================================================================ */
char *rtrim(char *s);



/* ================================================================
 * main():
 * Main function and orchestrator for Client
 * 
 * Flow:
 *  1. Validate arguments (IP, multicast range, port)
 *  2. Create socket and complete server address struct
 *  3. Open the data file
 *  4. Read loop: parse each line, serialize, send
 *  5. Cleanup and exit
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

    // Step 3: Open the data file
    FILE *fptr = openFile();
    
    printf("File opened successfully\n");
    printf("=====================================================\n\n");

    // Step 4: Read loop: parse each line, serialize, send
    char *line = NULL;
    size_t lineLen = 0;
    ssize_t lengthRead;
    int sentCount = 0;

    // getline() reads one line at a time
    while ((lengthRead = getline(&line, &lineLen, fptr)) != -1) {
        // Parse the line into a cJSON object
        cJSON *json = parseLine(line);
        if (json == NULL) {
            continue; // Skip invalid/empty lines
        }

        /*
         * Convert cJSON object to a JSON string.
         * This is what will be sent over the network.
         */
        char *jsonString = cJSON_PrintUnformatted(json);
        if (jsonString == NULL) {
            printf("Error: cJSON_Print() allocation failed, skipping\n");
            cJSON_Delete(json);
            continue;
        }

        // Print all key-value pairs.
        printJSONObject(json, MODE_CLIENT, 0);
        printf("\n");

        // Send the JSON string
        int bytesSent = sendto(sd, jsonString, strlen(jsonString), 0,
                               (struct sockaddr *)&server_address,
                               sizeof(server_address));
        
        if (bytesSent == -1) {
            perror("sendto");
        }
        else {
            printf("Sent %d bytes to %s:%d\n", bytesSent, argv[1], portNumber);
            printf("\n");
            sentCount++;
        }

        // Clean up the cJSON object and the JSON string
        cJSON_Delete(json);
        cJSON_free(jsonString);

        // Wait for 0.5 seconds before sending the next JSON object
        usleep(500000);
    }

    // Clean up the line buffer
    free(line);

    printf("Done! Sent %d JSON objects.\n", sentCount);

    // Clean up and exit
    fclose(fptr);
    close(sd);
    return 0;
}

/* ================================================================
 * hashToHex():
 * Converts a binary SHA256 hash (32 bytes) into a lowercase
 * hexadecimal string (64 characters + null terminator).
 *
 * Parameters:
 *   hash    - 32-byte binary hash from EVP_DigestFinal_ex()
 *   hexStr  - output buffer, must be at least 65 bytes
 * ================================================================ */
void hashToHex(const unsigned char *hash, char *hexStr) {
    for (int i = 0; i < SHA256_DIGEST_LENGTH; i++) {
        sprintf(hexStr + (i * 2), "%02x", hash[i]);
    }
    hexStr[SHA256_HEX_LENGTH - 1] = '\0';
}

/* ================================================================
 * computeSHA256():
 * Computes the SHA256 hash of a buffer using the OpenSSL EVP API.
 * 
 * This wraps the three-step EVP digest process:
 *   1. EVP_DigestInit_ex()  — initialize context for SHA-256
 *   2. EVP_DigestUpdate()   — feed data into the hash
 *   3. EVP_DigestFinal_ex() — finalize and retrieve the hash
 * 
 * Parameters:
 *   buffer     - data to hash
 *   bufferSize - number of bytes in buffer
 *   hash       - output buffer for 32-byte binary hash
 * 
 * Returns: 0 on success, -1 on error
 * ================================================================ */
int computeSHA256(const unsigned char *buffer, size_t bufferSize, unsigned char *hash) {
    unsigned int hashLength;

    // Create a new digest context
    EVP_MD_CTX *mdctx = EVP_MD_CTX_new();
    if (mdctx == NULL) {
        printf("Error: EVP_MD_CTX_new() failed\n");
        return -1;
    }

    // Initialize the digest context with SHA256
    // EVP_sha256() returns a pointer to the SHA256 algorithm.
    // NULL for the engine parameter means use the default engine.
    if (EVP_DigestInit_ex(mdctx, EVP_sha256(), NULL) != 1) {
        printf("Error: EVP_DigestInit_ex() failed\n");
        EVP_MD_CTX_free(mdctx);
        return -1;
    }

    // Feed the data into the hash computation
    // Feed the entire buffer at once.
    if (EVP_DigestUpdate(mdctx, buffer, bufferSize) != 1) {
        printf("Error: EVP_DigestUpdate() failed\n");
        EVP_MD_CTX_free(mdctx);
        return -1;
    }

    // Compute the final hash value
    // hash receives the 32 byte digest, hashLength receives the length of the digest.
    if (EVP_DigestFinal_ex(mdctx, hash, &hashLength) != 1) {
        printf("Error: EVP_DigestFinal_ex() failed\n");
        EVP_MD_CTX_free(mdctx);
        return -1;
    }

    // Clean up/Free the digest context
    EVP_MD_CTX_free(mdctx);
    return 0;
}

/* ================================================================
 * openFile() — Prompt for filename, open and return FILE*
 * ================================================================
 */
FILE *openFile() {
    FILE *fptr = NULL;
    char fileName[100]; // Buffer for user input (filename)

    while (1) {
        memset(fileName, 0, 100);
        printf("What is the name of the data file? ");

        if (fgets(fileName, sizeof(fileName), stdin) == NULL) {
            perror("fgets");
            exit(1);
        }

        rtrim(fileName);

        if (strlen(fileName) == 0) {
            printf("Error: Must enter a filename.\n");
            continue;
        }

        fptr = fopen(fileName, "r");
        if (fptr == NULL) {
            printf("Error: Could not open file %s\n", fileName);
            continue;
        }

        return fptr;
    }
}

/* ================================================================
 * parseLine() — Stateful tokenizer for key:value pairs
 * 
 * This function tokenizes a line of text into key:value pairs.
 * For each pair, it:
 *  1. Extracts the key (everything before the ':')
 *  2. Extracts the value (quoted or unquoted)
 *  3. Adds the pair to a cJSON object
 * 
 * Validation:
 *  - If any key or value on the line fails validation, the ENTIRE
 *    line is discarded.
 *  - Keys must be non-empty with no whitespace or colons.
 *  - Values can be quoted or unquoted.
 *  - Unquoted values may not contain whitespace.
 *  - Quoted values keep their enclosing quotes as part of the value
 *  - Escaped characters are are valid and become plain characters
 *  - Example input:  msg:"hello \"world\""
 *  - Stored key: msg
 *  - Stored value: "hello "world""
 * 
 * Returns: cJSON* on success, NULL on empty/invalid lines
 * ================================================================
 */
cJSON *parseLine(const char *line) {
    const char *pos = line; // Current read position in the line
    char key[MAX_TOKEN]; // Buffer for the current key
    char value[MAX_TOKEN]; // Buffer for the current value
    int pairCount = 0; // Number of key:value pairs added

    // Step 1: Skip leading whitespace
    while (*pos && isspace((unsigned char)*pos)) {
        pos++;
    }
    
    // If the line is empty, return NULL
    if (*pos == '\0' || *pos == '\n') {
        return NULL;
    }

    // Step 2: Create empty cJSON object
    cJSON *obj = cJSON_CreateObject();
    if (obj == NULL) {
        return NULL;
    }

    // Step 3: Main parsing loop
    while (*pos != '\0' && *pos != '\n') {
        
        // Skip whitespace between pairs
        while (*pos && *pos != '\n' && isspace((unsigned char)*pos)) {
            pos++;
        }

        // Check if we've reached the end after skipping whitespace
        if (*pos == '\0' || *pos == '\n') {
            break;
        }

        /*
         * Extract key
         * Valid key characters:
         *  - anything except whitespace, ':', '"', '\\', '\0', and '\n'.
         */
        const char *keyStart = pos;
        while (*pos != '\0' && *pos != '\n' && *pos != ':' &&
               !isspace((unsigned char)*pos) && *pos != '"' && *pos != '\\') {
            pos++;
        }

        // Check what character stopped the key scan (only ':' is a valid stop)
        if (*pos != ':') {
            if (isspace((unsigned char)*pos)) {
                printf("Warning: whitespace in key, skipping line\n");
            }
            else if (*pos == '"') {
                printf("Warning: quote character in key, skipping line\n");
            }
            else if (*pos == '\\') {
                printf("Warning: backslash in key, skipping line\n");
            }
            else {
                printf("Warning: no colon found in token, skipping line\n");
            }

            cJSON_Delete(obj);
            return NULL;
        }

        // Calculate key length
        int keyLen = (int)(pos - keyStart);

        // Empty key — colon appeared at the start, like ":value"
        if (keyLen == 0) {
            printf("Warning: empty key found, skipping line\n");
            cJSON_Delete(obj);
            return NULL;
        }

        // Key exceeds buffer size
        if (keyLen >= MAX_TOKEN) {
            printf("Warning: key too long, skipping line\n");
            cJSON_Delete(obj);
            return NULL;
        }

        // Copy key into buffer and null-terminate
        memcpy(key, keyStart, keyLen);
        key[keyLen] = '\0';

        // Advance past the ':' delimiter
        pos++;

        // Check for whitespace after colon
        if (isspace((unsigned char)*pos)) {
            printf("Warning: whitespace after colon for key '%s', skipping line\n", key);
            cJSON_Delete(obj);
            return NULL;
        }

        /* 
         * Extract value
         * 
         * Two modes: Quoted and Unquoted
         *  - Quoted: may contain spaces and escapes
         *  - Unquoted: may not contain spaces or backslashes
         */
        int valueLen = 0;

        // Quoted mode: value starts with '"'
        if (*pos == '"') {
            // Store the opening quote as part of the value
            value[0] = '"';
            valueLen++;

            // Advance past the opening quote
            pos++;

            // Walk through the quoted content
            while (*pos != '\0' && *pos != '\n') {

                // Check for escape sequences
                if (*pos == '\\') {
                    char nextChar = *(pos + 1);

                    // Trailing backslash — no character to escape.
                    if (nextChar == '\0' || nextChar == '\n') {
                        printf("Warning: trailing backslash in quoted value, skipping line\n");
                        cJSON_Delete(obj);
                        return NULL;
                    }

                    // Determine the escaped character
                    char escaped;
                    switch (nextChar) {
                        case '"': /* \" -> " */
                            escaped = '"';
                            break;
                        case '\\': /* \\ -> \ */
                            escaped = '\\';
                            break;
                        case 'n': /* \n -> newline */
                            escaped = '\n';
                            break;
                        case 't': /* \t -> tab */
                            escaped = '\t';
                            break;
                        case 'r': /* \r -> carriage return */
                            escaped = '\r';
                            break;
                        default:
                            printf("Warning: unrecognized escape sequence '\\%c' in quoted value, skipping line\n", nextChar);
                            cJSON_Delete(obj);
                            return NULL;
                    }

                    // Check if the value is too long
                    if (valueLen >= MAX_TOKEN - 1) {
                        printf("Warning: value too long, skipping line\n");
                        cJSON_Delete(obj);
                        return NULL;
                    }
                    value[valueLen] = escaped;
                    valueLen++;
                    
                    // Skip both the backslash and the escape char
                    pos += 2;
                }

                else if (*pos == '"') {
                    // Closing quote — end of quoted value
                    break; // Exit the loop, store the end quote after the loop
                }

                else {
                    // Regular character — copy it to the value buffer
                    // Check if the value is too long
                    if (valueLen >= MAX_TOKEN - 1) {
                        printf("Warning: value too long, skipping line\n");
                        cJSON_Delete(obj);
                        return NULL;
                    }
                    value[valueLen] = *pos;
                    valueLen++;
                    pos++;
                }
            }

            // Check for unclosed quote
            if (*pos != '"') {
                printf("Warning: unclosed quote, skipping line\n");
                cJSON_Delete(obj);
                return NULL;
            }

            // Store the closing quote as part of the value
            if (valueLen >= MAX_TOKEN - 1) {
                printf("Warning: value too long, skipping line\n");
                cJSON_Delete(obj);
                return NULL;
            }

            // Store the closing quote as part of the value
            value[valueLen] = '"';
            valueLen++;
            value[valueLen] = '\0';

            // Advance past the closing quote
            pos++;   
        }

        // Unquoted mode
        else {
            const char *valueStart = pos;

            /*
             * Walk through the unquoted content
             * Stopping at whitespace, newline, or backslash, or end of string.
             */
            while (*pos != '\0' && *pos != '\n' &&
                   !isspace((unsigned char)*pos) && *pos != '\\') {
                pos++;    
            }

            // Backslash in unquoted value — not allowed.
            if (*pos == '\\') {
                printf("Warning: backslash in unquoted value for key '%s', skipping line\n", key);
                cJSON_Delete(obj);
                return NULL;
            }

            valueLen = (int)(pos - valueStart);
            
            // Empty value — colon with nothing after it, like "key:"
            if (valueLen == 0) {
                printf("Warning: empty value for key '%s', skipping line\n", key);
                cJSON_Delete(obj);
                return NULL;
            }

            // Value exceeds buffer size
            if (valueLen >= MAX_TOKEN) {
                printf("Warning: value too long, skipping line\n");
                cJSON_Delete(obj);
                return NULL;
            }

            // Copy value into buffer and null-terminate
            memcpy(value, valueStart, valueLen);
            value[valueLen] = '\0';
        }

        /*
         * Type Detection and cJSON Object Construction
         *
         * 1. Boolean: "true" or "false" (case-insensitive)
         * 2. Number: valid numeric format (integers, floats, scientific notation)
         * 3. String: everything else
         * 4. Quoted values are always treated as strings.
         */

        // Quoted values are always strings
        if (value[0] == '"') {
            cJSON_AddStringToObject(obj, key, value);
        }
        // Boolean detection
        else if (strcasecmp(value, "true") == 0) {
            cJSON_AddBoolToObject(obj, key, 1);
        }
        else if (strcasecmp(value, "false") == 0) {
            cJSON_AddBoolToObject(obj, key, 0);
        }
        // Number detection using strtod()
        else {
            /*
             * strtod() converts a string to double:
             *  - Integers: "42", "-5", "+5"
             *  - Floats: "3.14", "-0.5"
             *  - Scientific notation: "1e10", "3.14e-2"
             *
             * Validate by checking:
             *  - endptr != value: at least one character was parsed
             *  - *endptr == '\0': entire string was consumed (no trailing chars)
             *  - errno != ERANGE: no overflow/underflow occurred
             */
            char *endptr;
            errno = 0;  // Clear errno before strtod() call
            double numValue = strtod(value, &endptr);

            if (endptr != value && *endptr == '\0' && errno != ERANGE) {
                // Valid number — store as cJSON number
                cJSON_AddNumberToObject(obj, key, numValue);
            }
            else {
                // Not a valid number — store as string
                cJSON_AddStringToObject(obj, key, value);
            }
        }

        pairCount++;
    }

    // If no pairs were successfully parsed, discard the object.
    if (pairCount == 0) {
        cJSON_Delete(obj);
        return NULL;
    }

    return obj;
}

/* ================================================================
 * rtrim() — Strip trailing whitespace
 * 
 * This function:
 *  1. Strips trailing whitespace (including newline) from a string
 *  2. Is used by openFile() to clean fgets() input
 * ================================================================
 */
char *rtrim(char *s) {
    char *back;

    // Guards against NULL or empty strings
    if (s == NULL || *s == '\0') {
        return s;
    }

    // Start at the last character of the string before the null terminator
    back = s + strlen(s) - 1;

    // Walk backwards while the character is whitespace
    while (back >= s && isspace((unsigned char)*back)) {
        back--;
    }

    // Place null terminator after the last non-whitespace character
    *(back + 1) = '\0';

    // Return the trimmed string
    return s;
}