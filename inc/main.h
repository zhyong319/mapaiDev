#ifndef __MY_GLOBAL__H__
#define __MY_GLOBAL__H__
#include <semaphore.h>
#include <stdio.h>
#include <unistd.h>
#include <stdint.h>
#include <pthread.h>
#include <sys/types.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <signal.h>
#include "mythread.h"
#include "mydef.h"
#include "uart.h"
#include "myproc.h"
#include "version.h"
#include <pthread.h>
#include <errno.h>
#include <string.h>
#include "myfile.h"
#include "mysignal.h"
#include "mysqlite3.h"
#include "mysocket.h"
#include "log.h"
#include <stdatomic.h>
#include <sys/prctl.h>

#define stepRepeatMSGCountMAX 1
extern MSG* ttyS0_copy;
extern MSG* ttyS0_verMSG; //保存生成的版本回复信息
extern MSG* ttyS0_initMSG; //保存生成的初始化回复信息
extern MSG* ttyS0_ackMSG; //保存生成的间巡回复信息
extern MSG* USBHIDdat_MSG; //保存usbhid要发送的信息
extern MSG* ttyS0_repeatMSG;//保存回复码牌机响应的数据，在主程序中调用
extern MSG* socket_MSG; // 保存网络接口发过来的数据，fd=clinet端， linux主机在网络通讯中是server,收银机是client
extern MSG* ttyS0_MSG;
extern MSG* ttyUSB_MSG;
extern MSG* ttyUSBHID_MSG;
extern YANINFO *pyaninfo;//指向烟结构体的指针
extern size_t quantity; //保存卷烟数据导入时的条码总数
extern TEL *ptel; //定义指向电话号码二维数组的指针
extern BILLINFO *pBillinfo;//保存小票的数据结构数据指针
extern uint8_t *pttyS0RxBuff; // 码牌机接收数据缓存指针
// extern uint8_t *pttyS1RxBuff; //收银机接收数据缓存指针
extern uint8_t *pttyUSBRxBuff; //码牌机键盘接收数据缓存指针
extern uint8_t *pttyUSBHIDRxBuff;//USB HID模块接收数据的缓存指针
extern atomic_bool isCashMode;
extern atomic_bool isTrasferMode;
extern atomic_int alarmTime;
extern atomic_bool usbhidDataValid;
extern pthread_mutex_t mtxMapaiStatus;
extern pthread_mutex_t mtxDisStatus;
extern pthread_mutex_t mtxValueCount;
extern pthread_mutex_t mtxUSBdat;
extern pthread_mutex_t mtxMapaidat;
extern pthread_mutex_t mtxCPYdata;
extern pthread_mutex_t mtxFlagLock;
extern pthread_mutex_t mtxKeyBoardLEDdev;
extern uint16_t DEBUG;
extern char** g_argv; //保存传入的参数
extern char* g_program_path; //保存传入的程序路径
extern int g_argc; //保存传入的参数总数
extern atomic_bool usbhidDataValidFlag;
extern atomic_int g_funMode;
void CacelRepeateTrsfer();
#endif
