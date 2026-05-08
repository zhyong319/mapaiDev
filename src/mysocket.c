#include "mysocket.h"

int serverSocket_fd;
int clientSocket_fd;
struct sockaddr_in serverSocket_addr;
struct sockaddr_in clientSocket_addr;
socklen_t socketaddrlen = sizeof(serverSocket_addr);
char buffer[BUFFER_SIZE];
int bytes_read;

int OpenSocket()
{
    int opt = 1;
    // 1. 创建套接字
    if ((serverSocket_fd = socket(AF_INET, SOCK_STREAM, 0)) == 0) 
    {
        PrintMesgStr("[ERROR] 创建套接字失败\n");
        WriteMessage2Errorlog("创建套接字失败\n");
        exit(EXIT_FAILURE);
    }
    // 2. 设置套接字选项 (端口复用)
    if (setsockopt(serverSocket_fd, SOL_SOCKET, SO_REUSEADDR | SO_REUSEPORT, &opt, sizeof(opt))) 
    {
        PrintMesgStr("[ERROR] 套接字配置失败\n");
        WriteMessage2Errorlog("套接字配置失败\n");
        exit(EXIT_FAILURE);
    }
    // 3. 绑定地址
    serverSocket_addr.sin_family = AF_INET;
    serverSocket_addr.sin_addr.s_addr = INADDR_ANY;
    serverSocket_addr.sin_port = htons(PORT);
    if (bind(serverSocket_fd, (struct sockaddr *)&serverSocket_addr, sizeof(serverSocket_addr)) < 0) 
    {
        PrintMesgStr("[ERROR] 套接字邦定失败\n");
        WriteMessage2Errorlog("套接字邦定失败\n");
        exit(EXIT_FAILURE);
    }
    // 4. 监听
    if (listen(serverSocket_fd, 10) < 0) 
    { //  backlog设为10
        PrintMesgStr("[ERROR] 套接字监听失败\n");
        WriteMessage2Errorlog("套接字监听失败\n");
        exit(EXIT_FAILURE);
    }

    return 0;
}