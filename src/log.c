#include <stdio.h>
#include <string.h>
#include <sys/time.h>
#include <time.h>
#include "mythread.h"

const char* logfileStr = "mapai.log";
FILE* fptr = NULL;

int OpenLogFile()
{
    fptr = fopen(logfileStr, "a+");
    if(fptr == NULL)
    {
        PrintMesgStr("[ERROR] 文件[mapai.log]打开失败\n");
        return 1;
    }
    PrintMesgStr("[NOTICE] 文件[mapai.log]打开成功\n");
    return 0;
}

int CloseLogFile()
{
    if(fptr != NULL)
    {
        fflush(fptr);
        fclose(fptr);
        fptr = NULL;
        PrintMesgStr("[NOTICE] 已关闭文件[mapai.log]\n");
    }
    return 0;
}

void WriteMessage2Errorlog(const char* errStr)
{
    if(fptr == NULL) return ;
    // 1. 获取高精度时间（微秒级）
    struct timeval tv;
    gettimeofday(&tv, NULL);

    // 2. 转换为本地时间结构
    struct tm tm_info;
    localtime_r(&tv.tv_sec, &tm_info);  // 线程安全版本（Linux）

    // 3. 格式化时分秒部分
    char time_str[64];              
    strftime(time_str, sizeof(time_str), "[%Y-%m-%d %H:%M:%S", &tm_info);

    // 4. 拼接毫秒（tv.tv_usec 是微秒，除以 1000 得到毫秒）
    int milliseconds = tv.tv_usec / 1000;
    char full_time_str[80];
    snprintf(full_time_str, sizeof(full_time_str), "%s.%03d] ", time_str, milliseconds);
     
    int ret = 0;
    ret = fwrite(full_time_str, sizeof(char), strlen(full_time_str), fptr);
    ret = fwrite(errStr, sizeof(char) , strlen(errStr), fptr);
    if(ret != strlen(errStr)) printf("写入的文件不完整！\n");
    fflush(fptr);
}