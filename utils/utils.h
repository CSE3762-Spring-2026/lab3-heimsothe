/* ================================================================
 * utils.h — Shared Utility Functions
 *
 * Common functions used by both client and server programs.
 * ================================================================ */

#ifndef UTILS_H
#define UTILS_H

#include "../cJSON.h"
#include <netinet/in.h>  // struct sockaddr_in

/* ================================================================
 * ProgramMode enum:
 * Specifies the program mode for shared functions.
 * ================================================================ */
typedef enum {
    MODE_CLIENT,
    MODE_SERVER
} ProgramMode;


/* ================================================================
 * validateArguments(): 
 * Validates command-line arguments for multicast client/server programs.
 * 
 * Checks:
 *  1. Argument count (expects 4: program name, IP, port, directory path)
 *  2. IPv4 address format using inet_pton()
 *  3. Multicast range check (first octet must be 224-239)
 *  4. Port is numeric (all digits) and in valid range (0-65535)
 *  5. Directory path exists and is a directory
 *
 * On any validation failure, prints a descriptive error and exits.
 * On success, the parsed IP is stored in *addr and port in *port,
 * and the directory path is stored in *dirPath.
 * ================================================================ */
void validateArguments(int argc, char *argv[], struct in_addr *addr, int *port, char **dirPath);


/* ================================================================
 * setupSocket(): 
 * Create and configure a UDP socket
 *
 * Behavior depends on mode:
 *  MODE_CLIENT: Creates socket, sets sin_family and sin_port.
 *               Does NOT set sin_addr (caller sets via inet_pton).
 *               Does NOT bind (OS assigns ephemeral port on sendto).
 *
 *  MODE_SERVER: Creates socket, sets SO_REUSEADDR and SO_REUSEPORT,
 *               sets sin_family, sin_port, sin_addr to INADDR_ANY,
 *               then binds to the address.
 * ================================================================ */
void setupSocket(int *sd, int port, struct sockaddr_in *address, ProgramMode mode);

#endif /* UTILS_H */
