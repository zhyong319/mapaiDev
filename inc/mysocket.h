#ifndef __MYSOCKET_H__
#define __MYSOCKET_H__
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include "mythread.h"

#define PORT 8899       // 监听端口，需与 usr-vcom 设置的目标端口一致
#define BUFFER_SIZE 5120
extern socklen_t socketaddrlen;
extern int serverSocket_fd;
extern struct sockaddr_in serverSocket_addr;
int OpenSocket();

#endif