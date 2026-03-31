

#ifndef __MYDEF__H__
#define __MYDEF__H__

#define YANITEMSIZE 300
#define _EANCODEMAX 14 
#define _NAMESTRMAX 17
#define _MAXITEM 99
#define _CONTEXMAX 14
typedef struct __ITEMINFO //每个条目的数据结构
{
    uint8_t serialNum; //实际小票中该条码的排序是从1开始
    uint8_t ean13Code[_EANCODEMAX]; //13位条码,多出一位存放'\0'
    uint8_t nameStr[_NAMESTRMAX]; //保存商品名称，多出一位存放'\0'
    uint8_t contex[_CONTEXMAX]; //保存商品规格，多出一位存放'\0'
    uint8_t quantity; // 数量
    double price; //单价
    double subTotal; // 该条码小计金额
}ITEMINFO;

typedef struct __BILLINFO
{
    uint8_t totalItem; //条目总数 从0开始计数
    double totalPrice; //总金额
    ITEMINFO itemInfo[_MAXITEM]; //定义99个条码  从0开始计数
    uint8_t billSN[16]; //小票中的单号信息 如：0013251016000020
}BILLINFO;

typedef struct __YANINFO
{
    uint8_t ean13[_EANCODEMAX];
    uint8_t price[8];
    uint16_t item;
}YANINFO;

typedef struct __TEL
{
    uint8_t tel[11];
}TEL;

typedef struct _BILLANALYSISSTRUCT
{ //用此结构体填充数组，方便偏移操作
    //商品信息第一行 共33个字节
    uint8_t num[2];  //序号
    uint8_t spcOffer; //特价 标志符
    uint8_t en13code[13]; //条码13位
    uint8_t name[16]; //商品名称16位
    uint8_t reserved1; //保留，其实是0X0D
    //商品信息第二行  共33个字节
    uint8_t reserved2[3]; //保留，其实是0X20,0X20,0X20
    uint8_t contex[13]; //规格，长度13个字符
    uint8_t quantity[2]; //数量，长度2个字符
    uint8_t price[7]; //单价，长度7个字符 XXXX.XX
    uint8_t subtotal[7]; //小计，长度7个字符 XXXX.XX
    uint8_t reserved3; //保留，其实是0X0D
}BillAnalysisStruct;

#endif
