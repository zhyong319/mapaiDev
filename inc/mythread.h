#include <stdio.h>
#include <stdint.h>
#include <pthread.h>
#include <string.h>
#include <uart.h>
#include <stdint.h>
#include <unistd.h>
#include "mydef.h"
#include "main.h"
#include <stdlib.h>
#include <sys/inotify.h>
#include <unistd.h>
#include <string.h>
#include <errno.h>
#include <stdarg.h>
#include "myfile.h"
#include "mysocket.h"

#ifndef __MYTHREAD_H__
#define __MYTHREAD_H__

#define EVENT_SIZE (sizeof(struct inotify_event))
#define BUF_LEN    (1024 * (EVENT_SIZE + 16))
// #define MSGBUFFSIZE 5120

typedef struct __MSG //描述一段数据
{
    int16_t fd; //保存设备描述符
    int16_t len; //保存这段数据的长度
    uint8_t buff[];  //保存这段数据的长度，柔性数组C99支持   
}MSG;

struct _MAPAISTATUS
{
    uint8_t count_1A;
    uint8_t count_1C;
    uint8_t workOK;
};

extern pthread_t socketThreadID; 
extern pthread_t USBHIDRxThreadID;
extern pthread_t ttyUSBRxThreadID;
extern pthread_t ttyS1RxThreadID;
extern pthread_t ttyS0RxThreadID; 
extern pthread_t fileModifyThreadID;

#define THREADMAXNUM 5
#define THREADALLLIVESTATUS 0x3f
extern pthread_t threadID[THREADMAXNUM];
extern struct _MAPAISTATUS mapaiStatus;
void* TTYS0RxThreadProcess(void *arg);
void* TxThreadProcess(void *msg);
void TTYtransferDat(void *msg);
void TTYtransferDatWithout(void *msg);
// void* TTYS1RxThreadProcess(void *msg);
void* TTYUSBRxThreadProcess(void *msg);
void USBHIDtransferDat(void *msg);
void* USBHIDTxThreadProcess(void *msg);
void* USBHIDRxThreadProcess(void *msg);
void PrintMesgStr(const char *format, ...);
void PrintDebugMesgStr(const char *format, ...);
uint8_t UpdateMapaiStatus(const uint8_t datType, struct _MAPAISTATUS* pStatus);
void WaitMapaiReady();
void* FileModifyThreadProcess(void* arg);
void* SocketThreadProcess(void *msg);
uint16_t GetMapaiStatus();
#endif

