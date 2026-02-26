# Makefile for client and server
CC = gcc
CFLAGS =  -g -Wall
SRCS = client.c utils/utils.c cJSON.c
HDRS = cJSON.h utils/utils.h

# setup for system
# OpenSSL is installed via Homebrew on macOS - we need to tell the compiler
# where to find the headers (-I) and where to find the libraries (-L)
OPENSSL_PREFIX = $(shell brew --prefix openssl)
CFLAGS += -I$(OPENSSL_PREFIX)/include
LDFLAGS = -L$(OPENSSL_PREFIX)/lib
LIBS = -lssl -lcrypto

all: client

client: $(SRCS) $(HDRS)
	$(CC) $(CFLAGS) -o $@ $(SRCS) $(LDFLAGS) $(LIBS)

clean:
	rm -f client