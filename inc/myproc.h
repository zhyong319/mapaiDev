#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>
#include "mythread.h"
#include "mydef.h"
#include "main.h"
#include <error.h>
#include <ctype.h>
#include <math.h>

#ifndef __MYPROC_H__
#define __MYPROC_H__

#define USBHIDKEYDATASIZE  sizeof(USBHID)
#define MAPAIKEYDATASIZE  12

struct __COMMAND
{
    uint8_t head;//开始头
    uint16_t len;//数据长度
    uint8_t order;//包序号
    uint8_t mode;//模式
    uint8_t dat[256];//数据
    uint8_t checksum; //校验
    //uint8_t OK; //有数据的标志
};

typedef struct __USBHIDKEYMSG
{
    uint8_t head1;
    uint8_t head2;
    uint8_t addr;
    uint8_t command;
    uint8_t len;
    uint8_t dat[8];
    uint8_t sum;
}USBHID;

enum __USBHIDKEYVALUE
{
    USBHIDKEY_0 = 0x27,
    USBHIDKEY_1 = 0x1E,
    USBHIDKEY_2 = 0x1F,
    USBHIDKEY_3 = 0x20,
    USBHIDKEY_4 = 0x21,
    USBHIDKEY_5 = 0x22,
    USBHIDKEY_6 = 0x23,
    USBHIDKEY_7 = 0x24,
    USBHIDKEY_8 = 0x25,
    USBHIDKEY_9 = 0x26,
    USBHIDKEY_CONFIRM = 0x28,
};

enum __KEYVALUES
{
    KEY_0 = 0x09,
    KEY_1 = 0x1F,
    KEY_2 = 0x0F,
    KEY_3 = 0x0E,
    KEY_4 = 0x02,
    KEY_5 = 0x01,
    KEY_6 = 0x10,
    KEY_7 = 0x05,
    KEY_8 = 0x04,
    KEY_9 = 0x03,
    KEY_DOT = 0x13,
    KEY_F1 = 0x0C,
    KEY_F2 = 0x1C,
    KEY_F3 = 0x1D,
    KEY_F4 = 0x1E,
    KEY_WORK = 0x08,
    KEY_MEMBER = 0x07,
    KEY_CANCEL = 0x06,
    KEY_MODIFY = 0x14,
    KEY_DELETE = 0x15,
    KEY_CONFIRM = 0x17,
    KEY_CASH = 0x0D
};

enum _DISPLAYVALUES
{
    DIS_LED_1 = 0x50,
    DIS_LED_2 = 0x3D,
    DIS_LED_3 = 0x79,
    DIS_LED_4 = 0x72,
    DIS_LED_5 = 0x6B,
    DIS_LED_6 = 0x6F,
    DIS_LED_7 = 0x53,
    DIS_LED_8 = 0x7F,
    DIS_LED_9 = 0x7B,
    DIS_LED_0 = 0x5F,
    DIS_LED_LINE = 0x20,
    DIS_LED_b = 0X6E,
    DIS_LED_o = 0X6C,
    DIS_LED_t = 0x2E,
    DIS_LED_pot = 0x80,
    DIS_LED_R = 0x07,
    DIS_LED_E = 0x2F,
    DIS_LED_A = 0x77,
    DIS_LED_n = 0x64,
    DIS_LED_d = 0x7C,
    DIS_LED_c = 0x2c,
    DIS_LED_P = 0x37,
    DIS_LED_N = 0x57,
    DIS_LED_C = 0x0f
};

extern struct __COMMAND mapaiCommand;
extern struct __COMMAND  keyCommand;
extern int16_t memberOrder; //成员的数组位置计数
extern int16_t maxMemberItem; //成员的总数，在主函数中获得 
extern pthread_mutex_t mtxDevComm;//声明一个互斥变量,发送线程使用，保障全局同时只有一个请求
void AnalysisMAPAICommand(const uint8_t *pdat);
void AnalysisKEYBOARDCommand(const uint8_t *pdat);
void GenerateVersionMsg(void *msg);
void GenerateInitMsg(void *msg);
void GenerateKeyReplyMsg(void *msg);
void GeneratePeriodResponseMsg(void *msg);
void GenerateKeyPressMsg(void *msg, const uint8_t key);
void GenerateKeyReleaseMsg(void *msg, const uint8_t key);
uint8_t GetKeyOrder(void);
uint16_t GetBillTotalItem(const uint8_t *pdat);
double GetBillTotalPrice(const uint8_t *pdat);
//uint16_t GetBillEan13Code(uint8_t *pdat, BILLINFO *pbill);
int16_t GetYanFileItem(const uint8_t *pbuff, const off_t size);
YANINFO *ConvertFile2Struc(const uint8_t *pbuff, const off_t size, const size_t totalItem);
uint16_t MatchEAN13CODE(const BILLINFO *pbill, const YANINFO *pyaninfo);
uint16_t TrasferMatchKey(void *msg, const int8_t dat);
int16_t GetMemberItemCount(const uint8_t *pbuff, const off_t file_size);
TEL *GetMemberItemContent(const uint8_t *pbuff, const off_t file_size);
int16_t GetMemberOrder(void);
void TransferMembers(void *msg);
int8_t ConvertASCLL2USBHID(const int8_t keyvalue);
void GenerateUSBHIDKeyPressMsg(void *msg, const uint8_t keyvalue);
void GenerateUSBHIDKeyReleaseMsg(void *msg);
void TransferUSBHIDKey(void *msg, uint8_t keyvalue);
void GenerateUSBHIDCmdGetInfoMsg(void *msg);
void GenerateUSBHIDResetMsg(void *msg);
uint8_t IsReturnBill(const uint8_t *pdat);
void SetMemberOrderForward(void);
void SetMemberOrderBack(void);
void SyncKeyOrder(const uint8_t nOrder);
void MutexInit(pthread_mutex_t* pmtx); //初始化MUTEX变量，失败直接退出程序
uint16_t AnalysisBill(const uint8_t *pdat, BILLINFO *pbill); //对小票数据进行解析，获取条码、单价、规格等数据
uint16_t DeleteStrSpaceAtHead(uint8_t* ptrSrc,  const uint16_t strlen); //删除字符串开头的所有空格符
void DisplayTotalCash(const double total);
void DisplayLEDClear();
void DisplayLEDTime();
void DisplayLEDWelcom();
void DisplayLEDTest();
void DisplayLEDerror(const uint8_t dat);
void DisplayLEDLine();
void DisplayLEDTrasfer();
void format_string(char *str);
void TransferKeyBoardledDat(void *msg);
#endif