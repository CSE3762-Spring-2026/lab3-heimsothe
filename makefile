# Makefile for client and server

CC = gcc
SRCS = client.c file_processing.c utils/utils.c cJSON.c
HDRS = cJSON.h file_processing.h utils/utils.h
CFLAGS = -g -Wall

# setup for system
LIBS = -lssl -lcrypto

all: client

client: $(SRCS) $(HDRS)
	$(CC) $(CFLAGS) -o $@ $(SRCS) $(LIBS)

clean:
	rm -f client