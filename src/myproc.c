#include "myproc.h"
struct __COMMAND  mapaiCommand;
struct __COMMAND  keyCommand;

uint8_t keyOrder = 0; //按键包计数
int16_t memberOrder = 0; //成员的数组位置计数
int16_t maxMemberItem; //成员的总数，在主函数中获得
pthread_mutex_t mtxDevComm; //设置发送设备锁

void MutexInit(pthread_mutex_t* pmtx) 
{//初始化MUTEX变量，失败直接退出程序
    if (pthread_mutex_init(pmtx, NULL) != 0)
    {
        fprintf(stderr, "[ERROR] 初始化互斥锁失败.\n");
        exit(EXIT_FAILURE);
    } 
}

//送出去的数据包计算
uint8_t GetKeyOrder(void)
{
    //按键计数，在开始传数据时，置0，然后累加，
    return keyOrder++;
}

//将当前的包计数与码牌机的同步
void SyncKeyOrder(const uint8_t nOrder)
{   
    keyOrder = nOrder;
    keyOrder++;//自加1，为下次做准备
}

//会员当前位置+1
void SetMemberOrderForward(void) 
{
    if(++memberOrder >= maxMemberItem) memberOrder = 0;
}

//会员当前位置-1
void SetMemberOrderBack(void)
{
    if(--memberOrder < 0) memberOrder = maxMemberItem - 1;
}

//表示是第几组号码
int16_t GetMemberOrder(void)
{
    //memberOrder全局变量
    return memberOrder;
}

//分析码牌机过来的数据命令
void AnalysisMAPAICommand(const uint8_t *pdat)
{
    uint16_t ii = 0;
    memset(&mapaiCommand, 0, sizeof(mapaiCommand));
    mapaiCommand.head = *(pdat+0);
    mapaiCommand.len = (uint16_t)*(pdat+1);
    mapaiCommand.len <<= 8;
    mapaiCommand.len |= (uint16_t)*(pdat+2);
    mapaiCommand.order = *(pdat+3);
    mapaiCommand.mode = *(pdat+4);
    for(ii=0; ii<mapaiCommand.len; ii++) //有效数据，包括前面包序和类型2个字节，不包含结束符0x03和校验位
    {
        mapaiCommand.dat[ii] = *(pdat+3+ii);
    }
    mapaiCommand.checksum = *(pdat+4+mapaiCommand.len);
    SyncKeyOrder(mapaiCommand.order); //将按键包序与码牌机发送过来的包序同步
    //结束
}

//将ASCLL码转为USBHID键值

int8_t ConvertASCLL2USBHID(const int8_t keyvalue)
{
    uint8_t usbHIDkeyValue = keyvalue;
    switch (keyvalue)
    {
        case 0x30:
            usbHIDkeyValue = USBHIDKEY_0;
            break;
        case 0x31:
            usbHIDkeyValue = USBHIDKEY_1;
            break;
        case 0x32:
            usbHIDkeyValue = USBHIDKEY_2;
            break;
        case 0x33:
            usbHIDkeyValue = USBHIDKEY_3;
            break;
        case 0x34:
            usbHIDkeyValue = USBHIDKEY_4;
            break;
        case 0x35:
            usbHIDkeyValue = USBHIDKEY_5;
            break;
        case 0x36:
            usbHIDkeyValue = USBHIDKEY_6;
            break;
        case 0x37:
            usbHIDkeyValue = USBHIDKEY_7;
            break;
        case 0x38:
            usbHIDkeyValue = USBHIDKEY_8;
            break;
        case 0x39:
            usbHIDkeyValue = USBHIDKEY_9;
            break;
        case 0x17:
            usbHIDkeyValue = USBHIDKEY_CONFIRM;
            break;
        default:
            usbHIDkeyValue = keyvalue;
            break;
    }
    return usbHIDkeyValue;
}

//生成按下USB HID 键值
void GenerateUSBHIDKeyPressMsg(void *msg, const uint8_t keyvalue)
{
    pthread_mutex_lock(&mtxUSBdat);
    MSG *pmsg = (MSG*)msg;
    USBHID usbKey;
    usbKey.head1 = 0x57;
    usbKey.head2 = 0xab;
    usbKey.addr = 0x00;
    usbKey.command = 0x02;
    usbKey.len = 0x08;
    usbKey.dat[0] = 0x00;
    usbKey.dat[1] = 0x00;
    usbKey.dat[2] = ConvertASCLL2USBHID(keyvalue);
    usbKey.dat[3] = 0x00;
    usbKey.dat[4] = 0x00;
    usbKey.dat[5] = 0x00;
    usbKey.dat[6] = 0x00;
    usbKey.dat[7] = 0x00;
    usbKey.sum = usbKey.head1 + usbKey.head2 + usbKey.addr + usbKey.command + usbKey.len\
    +usbKey.dat[0] + usbKey.dat[1] + usbKey.dat[2] + usbKey.dat[3]\
    + usbKey.dat[4] + usbKey.dat[5] + usbKey.dat[6] + usbKey.dat[7];
    pmsg->len = usbKey.len + 6;
    // CP usbhid DAT TO MSG->BUFF
    uint8_t *pusbKey = (uint8_t*)&usbKey;
    for(uint8_t ii=0; ii<(sizeof(USBHID)); ii++)
    {
        pmsg->buff[ii] = *(pusbKey+ii);
    }
    pthread_mutex_unlock(&mtxUSBdat);
}

//生成释放USB HID 键值
void GenerateUSBHIDKeyReleaseMsg(void *msg)
{
    pthread_mutex_lock(&mtxUSBdat);
    MSG *pmsg = (MSG*)msg;
    USBHID usbKey;
    usbKey.head1 = 0x57;
    usbKey.head2 = 0xab;
    usbKey.addr = 0x00;
    usbKey.command = 0x02;
    usbKey.len = 0x08;
    usbKey.dat[0] = 0x00;
    usbKey.dat[1] = 0x00;
    usbKey.dat[2] = 0x00;
    usbKey.dat[3] = 0x00;
    usbKey.dat[4] = 0x00;
    usbKey.dat[5] = 0x00;
    usbKey.dat[6] = 0x00;
    usbKey.dat[7] = 0x00;
    usbKey.sum = usbKey.head1 + usbKey.head2 + usbKey.addr + usbKey.command + usbKey.len\
    +usbKey.dat[0] + usbKey.dat[1] + usbKey.dat[2] + usbKey.dat[3]\
    + usbKey.dat[4] + usbKey.dat[5] + usbKey.dat[6] + usbKey.dat[7];
    pmsg->len = usbKey.len + 6;
    // CP usbhid DAT TO MSG->BUFF
    uint8_t *pusbKey = (uint8_t*)&usbKey;
    for(uint8_t ii=0; ii<(sizeof(USBHID)); ii++)
    {
        pmsg->buff[ii] = *(pusbKey+ii);
    }
    pthread_mutex_unlock(&mtxUSBdat);
}

//发送USB HID键盘数据
void TransferUSBHIDKey(void *msg, uint8_t keyvalue)
{
    GenerateUSBHIDKeyPressMsg(msg, keyvalue);
    USBHIDtransferDat(msg);
    usleep(5200);
    GenerateUSBHIDKeyReleaseMsg(msg);
    USBHIDtransferDat(msg);
    if(keyvalue == USBHIDKEY_CONFIRM) //是确认键
    usleep(700000);
    else 
    usleep(9200);

}

//用7步生成 <序号，版本> 数据
void GenerateVersionMsg(void *msg) //用7步生成 <序号，版本> 数据
{
//   02  |  00 0A   |   04   | 16    | AC 6E 1E 90 0F C7 9A D0  |  03   |   D5   |     码牌机发过来的数据
//   ====|==========|========|=======|==========================| ===   |======= |
//   开始 | 字节长度 |  包序   | 类型  |                数据      |  结束  |  校验位 | 

//   06 02 |  00 0D  |  00 |  1A   | 00 00 4B 42 44 5F 56 |  32 2E 30 31 |   03 |  4D   |   键盘响应的数据
//   ======|=========|=====|=======|======================|==============|======|=======|
//   开始  | 字节长度 | 包序 | 类型  |      数据            |  版本号       | 结束 | 校验位 | 
//     0        1        2     3           4                   5             6      7     
    pthread_mutex_lock(&mtxMapaidat);
    MSG *pmsg = (MSG*)msg;
    uint8_t *pbuff = ((MSG*)msg)->buff; 
    uint8_t sn[7] = {0x00, 0x00, 0x4B, 0x42, 0x44, 0x5F, 0x56};//KBD_V
    uint8_t ver[4] = {0x32, 0x2E, 0x30, 0x31}; //2.01
    uint8_t stepStatus = 0;
    uint16_t iCount = 0; //用于计数，写入数据的长度，写一个数据+1
    while(stepStatus <= 7) //用7步生成 <序号，版本> 数据
    {
        if(iCount >= TTYS0RXBUFFSIZE)
        {
            stepStatus = 0; //超出缓冲区
            PrintMesgStr("[ERROR] TTYS0BUFFSIZE缓冲区溢出<生成版本数据时>\n");
            WriteMessage2Errorlog("TTYS0BUFFSIZE缓冲区溢出<生成版本数据时>\n");
            break;
        }
        switch (stepStatus)
        {
            case 0: //head 
                *(pbuff+iCount) = 0x06;
                iCount++;
                *(pbuff+iCount) = 0x02;
                iCount++;
                stepStatus = 1;
                break;

            case 1: // msg len
                *(pbuff+iCount) = 0x00;
                iCount++;
                *(pbuff+iCount) = 0x0D;
                iCount++;
                stepStatus = 2;
                break;

            case 2: // order
                *(pbuff+iCount) = mapaiCommand.order;
                iCount++;
                stepStatus = 3;
                break;

            case 3: //mode
                *(pbuff+iCount) = mapaiCommand.mode;
                iCount++;
                stepStatus = 4;
                break;

            case 4: // data
                for(uint8_t ii=0; ii<sizeof(sn); ii++)
                {
                    *(pbuff+iCount) = sn[ii];
                    iCount++;
                }
                stepStatus = 5;
                break;
            
            case 5: //version
                for(uint8_t ii=0; ii<sizeof(ver); ii++)
                {
                    *(pbuff+iCount) = ver[ii];
                    iCount++;
                }
                stepStatus = 6;
                break;
            
            case 6: // end byte
                *(pbuff+iCount) = 0x03;
                iCount++;
                stepStatus = 7;
                break;
            
            case 7: //checksum
                uint8_t xorsum = 0;
                for(uint16_t ii=0; ii<iCount; ii++)
                {
                    xorsum ^= *(pbuff+ii);
                }
                xorsum ^= 0x04;
                *(pbuff+iCount) = xorsum;
                iCount++;
                pmsg->len = iCount;
                stepStatus = 8; //结束SWITCH循环
                break;

            default:
                stepStatus = 0;
                break;                
        } //switch end
    } // while end
    pthread_mutex_unlock(&mtxMapaidat);
}

//用6步生成 <按键响应> 数据
void GenerateKeyReplyMsg(void *msg) //用6步生成 <按键响应> 数据
{
//   06 02 |  00 04  |  00 |  1C   |        00 00         |   03 |  4D   |   键盘响应的数据
//   ======|=========|=====|=======|======================|======|=======|
//   开始  | 字节长度 | 包序 | 类型  |      数据            | 结束  | 校验位 | 
//     0        1        2     3           4                  5      6    
    pthread_mutex_lock(&mtxMapaidat);
    MSG *pmsg = (MSG*)msg;
    uint8_t *pbuff = ((MSG*)msg)->buff;
    uint8_t dat[2] = {0x00, 0x00};
    uint8_t stepStatus = 0;
    uint16_t iCount = 0; //用于计数，写入数据的长度，写一个数据+1
    while(stepStatus <= 6) //用 6 步生成 <初始化> 数据
    {
        if(iCount >= TTYS0RXBUFFSIZE)
        {
            stepStatus = 0; //超出缓冲区
            PrintMesgStr("[ERROR] TTYS0BUFFSIZE缓冲区溢出<生成按键响应数据>\n");
            WriteMessage2Errorlog("TTYS0BUFFSIZE缓冲区溢出<生成按键响应数据>\n");
            break;
        }
        switch (stepStatus)
        {
            case 0: //head 
                *(pbuff+iCount) = 0x06;
                iCount++;
                *(pbuff+iCount) = 0x02;
                iCount++;
                stepStatus = 1;
                break;

            case 1: // msg len
                *(pbuff+iCount) = 0x00;
                iCount++;
                *(pbuff+iCount) = 0x04;
                iCount++;
                stepStatus = 2;
                break;

            case 2: // order
                *(pbuff+iCount) = mapaiCommand.order;
                iCount++;
                stepStatus = 3;
                break;

            case 3: //mode
                *(pbuff+iCount) = mapaiCommand.mode;
                iCount++;
                stepStatus = 4;
                break;

            case 4: // data
                for(uint8_t ii=0; ii<sizeof(dat); ii++)
                {
                    *(pbuff+iCount) = dat[ii];
                    iCount++;
                }
                stepStatus = 5;
                break;
            
            case 5: // end byte
                *(pbuff+iCount) = 0x03;
                iCount++;
                stepStatus = 6;
                break;
            
            case 6: //checksum
                uint8_t xorsum = 0;
                for(uint16_t ii=0; ii<iCount; ii++)
                {
                    xorsum ^= *(pbuff+ii);
                }
                xorsum ^= 0x04;
                *(pbuff+iCount) = xorsum;
                iCount++;
                pmsg->len = iCount;
                stepStatus = 7; //结束SWITCH循环
                break;

            default:
                stepStatus = 0;
                break;                
        } //switch end
    } // while end
    pthread_mutex_unlock(&mtxMapaidat);
}


//用6步生成 <RESET> 数据
void GenerateInitMsg(void *msg) //用6步生成 <初始化> 数据
{
//   06 02 |  00 04  |  00 |  1C   |        00 00         |   03 |  4D   |   键盘响应的数据
//   ======|=========|=====|=======|======================|======|=======|
//   开始  | 字节长度 | 包序 | 类型  |      数据            | 结束  | 校验位 | 
//     0        1        2     3           4                  5      6  
    pthread_mutex_lock(&mtxMapaidat);
    MSG *pmsg = (MSG*)msg;
    uint8_t *pbuff = ((MSG*)msg)->buff;
    uint8_t dat[2] = {0x00, 0x00};
    uint8_t stepStatus = 0;
    uint16_t iCount = 0; //用于计数，写入数据的长度，写一个数据+1
    while(stepStatus <= 6) //用 6 步生成 <初始化> 数据
    {
        if(iCount >= TTYS0RXBUFFSIZE)
        {
            stepStatus = 0; //超出缓冲区
            PrintMesgStr("[ERROR] TTYS0BUFFSIZE缓冲区溢出<生成复位数据>\n");
            WriteMessage2Errorlog("TTYS0BUFFSIZE缓冲区溢出<生成复位数据>\n");
            break;
        }
        switch (stepStatus)
        {
            case 0: //head 
                *(pbuff+iCount) = 0x06;
                iCount++;
                *(pbuff+iCount) = 0x02;
                iCount++;
                stepStatus = 1;
                break;

            case 1: // msg len
                *(pbuff+iCount) = 0x00;
                iCount++;
                *(pbuff+iCount) = 0x04;
                iCount++;
                stepStatus = 2;
                break;

            case 2: // order
                *(pbuff+iCount) = mapaiCommand.order;
                iCount++;
                stepStatus = 3;
                break;

            case 3: //mode
                *(pbuff+iCount) = mapaiCommand.mode;
                iCount++;
                stepStatus = 4;
                break;

            case 4: // data
                for(uint8_t ii=0; ii<sizeof(dat); ii++)
                {
                    *(pbuff+iCount) = dat[ii];
                    iCount++;
                }
                stepStatus = 5;
                break;
            
            case 5: // end byte
                *(pbuff+iCount) = 0x03;
                iCount++;
                stepStatus = 6;
                break;
            
            case 6: //checksum
                uint8_t xorsum = 0;
                for(uint16_t ii=0; ii<iCount; ii++)
                {
                    xorsum ^= *(pbuff+ii);
                }
                xorsum ^= 0x04;
                *(pbuff+iCount) = xorsum;
                iCount++;
                pmsg->len = iCount;
                stepStatus = 7; //结束SWITCH循环
                break;

            default:
                stepStatus = 0;
                break;                
        } //switch end
    } // while end
    pthread_mutex_unlock(&mtxMapaidat);
}

//用6步生成 <周期应答> 数据
void GeneratePeriodResponseMsg(void *msg) //用6步生成 <周期应答> 数据
{
//   06 02 |  00 0C  |  04 |  16   | 00 00 F6 22 80 0F 90 8A C2 A9  |   03 |  4D   |   键盘响应的数据
//   ======|=========|=====|=======|================================|======|=======|
//   开始  | 字节长度 | 包序 | 类型  |            数据                | 结束  | 校验位 | 
//     0        1        2     3                 4                      5      6    
    pthread_mutex_lock(&mtxMapaidat);
    MSG *pmsg = (MSG*)msg;
    uint8_t *pbuff = ((MSG*)msg)->buff;
    uint8_t stepStatus = 0;
    uint16_t iCount = 0; //用于计数，写入数据的长度，写一个数据+1
    while(stepStatus <= 6) //用 6 步生成 <初始化> 数据
    {
        if(iCount >= TTYS0RXBUFFSIZE)
        {
            stepStatus = 0; //超出缓冲区
            PrintMesgStr("[ERROR] TTYS0BUFFSIZE缓冲区溢出<生成应答数据时>\n");
            WriteMessage2Errorlog("TTYS0BUFFSIZE缓冲区溢出<生成应答数据时>\n");
            break;
        }
        switch (stepStatus)
        {
            case 0: //head 
                *(pbuff+iCount) = 0x06;
                iCount++;
                *(pbuff+iCount) = 0x02;
                iCount++;
                stepStatus = 1;
                break;

            case 1: // msg len
                *(pbuff+iCount) = 0x00;
                iCount++;
                *(pbuff+iCount) = 0x0C;
                iCount++;
                stepStatus = 2;
                break;

            case 2: // order
                *(pbuff+iCount) = mapaiCommand.order;
                iCount++;
                stepStatus = 3;
                break;

            case 3: //mode
                *(pbuff+iCount) = mapaiCommand.mode;
                iCount++;
                stepStatus = 4;
                break;

            case 4: // data
                *(pbuff+iCount) = 0x00; //前2字节填充0x00,0x00
                iCount++;
                *(pbuff+iCount) = 0x00;
                iCount++;
                for(uint8_t ii=0; ii<mapaiCommand.len-2; ii++)
                {
                    *(pbuff+iCount) = mapaiCommand.dat[2+ii];
                    iCount++;
                }
                stepStatus = 5;
                break;
            
            case 5: // end byte
                *(pbuff+iCount) = 0x03;
                iCount++;
                stepStatus = 6;
                break;
            
            case 6: //checksum
                uint8_t xorsum = 0;
                for(uint16_t ii=0; ii<iCount; ii++)
                {
                    xorsum ^= *(pbuff+ii);
                }
                xorsum ^= 0x04;
                *(pbuff+iCount) = xorsum;
                iCount++;
                pmsg->len = iCount;
                stepStatus = 7; //结束SWITCH循环
                break;

            default:
                stepStatus = 0;
                break;                
        } //switch end
    } // while end
    pthread_mutex_unlock(&mtxMapaidat);
}

//生成 <按键 按下> 数据
void GenerateKeyPressMsg(void *msg, const uint8_t key) //生成 <按键 按下> 数据
{
//   02    |  00 06  |  05 |  A3   |   00 00 01 1F   |   03 |  4D   |   数据第三字节01:按下， 00：释放
//   ======|=========|=====|=======|=================|======|=======|   数据第四字节1F 键值
//   开始  | 字节长度 | 包序 | 类型  |         数据    | 结束  | 校验位 | 
//     0        1        2     3              4          5      6    
    pthread_mutex_lock(&mtxMapaidat);
    MSG *pmsg = (MSG*)msg;
    uint8_t *pbuff = ((MSG*)msg)->buff;
    uint8_t stepStatus = 0;
    uint16_t iCount = 0; //用于计数，写入数据的长度，写一个数据+1
    while(stepStatus <= 6) //用 6 步生成 <按键> 数据
    {
        if(iCount >= TTYS0RXBUFFSIZE)
        {
            stepStatus = 0; //超出缓冲区
            PrintMesgStr("[ERROR] TTYS0BUFFSIZE缓冲区溢出<生成按键按下数据时>\n");
            WriteMessage2Errorlog("TTYS0BUFFSIZE缓冲区溢出<生成按键按下数据时>\n");
            break;
        }
        switch (stepStatus)
        {
            case 0: //head 
                *(pbuff+iCount) = 0x02;
                iCount++;
                stepStatus = 1;
                break;

            case 1: // msg len
                *(pbuff+iCount) = 0x00;
                iCount++;
                *(pbuff+iCount) = 0x06;
                iCount++;
                stepStatus = 2;
                break;

            case 2: // order
                *(pbuff+iCount) = GetKeyOrder();
                iCount++;
                stepStatus = 3;
                break;

            case 3: //mode
                *(pbuff+iCount) = 0xA3;
                iCount++;
                stepStatus = 4;
                break;

            case 4: // data
                *(pbuff+iCount) = 0x00; //前2字节填充0x00,0x00
                iCount++;
                *(pbuff+iCount) = 0x00;
                iCount++;
                *(pbuff+iCount) = 0x01; //键按下 0x01, 松开0x00
                iCount++;
                *(pbuff+iCount) = key; //键值
                iCount++;
                stepStatus = 5;
                break;
            
            case 5: // end byte
                *(pbuff+iCount) = 0x03;
                iCount++;
                stepStatus = 6;
                break;
            
            case 6: //checksum
                uint8_t xorsum = 0;
                for(uint16_t ii=0; ii<iCount; ii++)
                {
                    xorsum ^= *(pbuff+ii);
                }
                xorsum ^= 0x02;
                *(pbuff+iCount) = xorsum;
                iCount++;
                pmsg->len = iCount;
                stepStatus = 7; //结束SWITCH循环
                break;

            default:
                stepStatus = 0;
                break;                
        } //switch end
    } // while end
    pthread_mutex_unlock(&mtxMapaidat);
}


//生成 <按键 松开> 数据
void GenerateKeyReleaseMsg(void *msg, const uint8_t key) //生成 <按键 松开> 数据
{
//   02    |  00 06  |  05 |  A3   |   00 00 00 1F   |   03 |  4D   |   数据第三字节01:按下， 00：释放
//   ======|=========|=====|=======|=================|======|=======|   数据第四字节1F 键值
//   开始  | 字节长度 | 包序 | 类型  |         数据    | 结束  | 校验位 | 
//     0        1        2     3              4          5      6   
    pthread_mutex_lock(&mtxMapaidat);
    MSG *pmsg = (MSG*)msg;
    uint8_t *pbuff = ((MSG*)msg)->buff;
    uint8_t stepStatus = 0;
    uint16_t iCount = 0; //用于计数，写入数据的长度，写一个数据+1
    while(stepStatus <= 6) //用 6 步生成 <按键> 数据
    {
        if(iCount >= TTYS0RXBUFFSIZE)
        {
            stepStatus = 0; //超出缓冲区
            PrintMesgStr("[ERROR] TTYS0BUFFSIZE缓冲区溢出<生成按按释放数据时>\n");
            WriteMessage2Errorlog("TTYS0BUFFSIZE缓冲区溢出<生成按按释放数据时>\n");
            break;
        }
        switch (stepStatus)
        {
            case 0: //head 
                *(pbuff+iCount) = 0x02;
                iCount++;
                stepStatus = 1;
                break;

            case 1: // msg len
                *(pbuff+iCount) = 0x00;
                iCount++;
                *(pbuff+iCount) = 0x06;
                iCount++;
                stepStatus = 2;
                break;

            case 2: // order
                *(pbuff+iCount) = GetKeyOrder();
                iCount++;
                stepStatus = 3;
                break;

            case 3: //mode
                *(pbuff+iCount) = 0xA3;
                iCount++;
                stepStatus = 4;
                break;

            case 4: // data
                *(pbuff+iCount) = 0x00; //前2字节填充0x00,0x00
                iCount++;
                *(pbuff+iCount) = 0x00;
                iCount++;
                *(pbuff+iCount) = 0x00; //键按下 0x01, 松开0x00
                iCount++;
                *(pbuff+iCount) = key; //键值
                iCount++;
                stepStatus = 5;
                break;
            
            case 5: // end byte
                *(pbuff+iCount) = 0x03;
                iCount++;
                stepStatus = 6;
                break;
            
            case 6: //checksum
                uint8_t xorsum = 0;
                for(uint16_t ii=0; ii<iCount; ii++)
                {
                    xorsum ^= *(pbuff+ii);
                }
                xorsum ^= 0x02;
                *(pbuff+iCount) = xorsum;
                iCount++;
                pmsg->len = iCount;
                stepStatus = 7; //结束SWITCH循环
                break;

            default:
                stepStatus = 0;
                break;                
        } //switch end
    } // while end
    pthread_mutex_unlock(&mtxMapaidat);
}
// //解析数据
// uint16_t AnalysisBillData(uint8_t *pdat, BILLINFO *pbill)
// {
//     //pbill->pBuff = pdat;
//     return 0;
// }

//判断是否是退货单， 0=不是  1=是
uint8_t IsReturnBill(const uint8_t *pdat)
{
    uint16_t iCount = 0;
    uint8_t stepStatus = 0;
    uint8_t isExsit = 0;
    while(stepStatus < 3)
    {
        if((iCount+7) >=SOCKETBUFFSIZE) 
        {
            break;
        }
        switch(stepStatus)
        {
            case 0: //初始化，准备就绪
                iCount = 0;
                stepStatus = 1;
                isExsit = 0;
                break;
            case 1: //查找特定的字符 GB2312编码 "退货单**"
                if((*(pdat+iCount) == 0xCD) && (*(pdat+iCount+1) == 0xCB) && \
                (*(pdat+iCount+2) == 0xBB) && (*(pdat+iCount+3) == 0xF5) && \
                (*(pdat+iCount+4) == 0xB5) && (*(pdat+iCount+5) == 0xA5) && \
                (*(pdat+iCount+6) == 0x2A) && (*(pdat+iCount+7) == 0x2A))
                {
                    isExsit = 1;
                    stepStatus = 2;
                }
                iCount++;
                break;
            case 2:
                stepStatus = 3;
                break;
            default:
                break;
        
        }// SWITCH END

    } // WHILE END

    return isExsit; //返回结果
} //FUNCATION END


//获取小票数据中的物品信息合计
uint16_t GetBillTotalItem(const uint8_t *pdat)
{ 
    uint16_t iCount=0;
    uint8_t stepStatus = 0;
    int8_t ascllbuff[7];
    uint16_t ascllbuffOffset=0;
    uint16_t itemCount=0;
  //  PrintMesgStr("GetToalItem running...\n");
    while(stepStatus<4) //5步完成数据检索
    {
        if(iCount >=SOCKETBUFFSIZE) 
        {
            stepStatus = 0; //超出缓冲区
            PrintMesgStr("[ERROR] 读取小票数据时缓冲区溢出\n");
            WriteMessage2Errorlog("读取小票数据时缓冲区溢出\n");
            break;
        }
        switch(stepStatus)
        {
            case 0: //初始化，准备就绪
           // PrintMesgStr("GetToalItem: stepStatus: %d, iCount: %d\n", stepStatus, iCount);
                iCount = 0;
                ascllbuffOffset = 0;
                itemCount = 0;
                memset(ascllbuff, 0, sizeof(ascllbuff));
                stepStatus = 1;              
                break;
            case 1: // search and locate  //合计:
               // PrintMesgStr("GetToalItem: stepStatus: %d, iCount: %d\n", stepStatus, iCount);
                if((*(pdat+iCount) == 0xBA) && (*(pdat+iCount+1) == 0xCF) && \
                (*(pdat+iCount+2) == 0xBC) && (*(pdat+iCount+3) == 0xC6) && \
                (*(pdat+iCount+4) == 0x3A))
                { // FIND “合计:”字符
            //        PrintMesgStr("GetToalItem: find flag!\n");
                    iCount +=4;
                    stepStatus = 2;
                }
                iCount++;
                break;
            case 2: //copy valid data
                if((*(pdat+iCount)) == 0x20) //有空格就跳过空格
                {
                    iCount++;
                    break;
                }
               // if((*(pdat+iCount+1) == 0x20)) stepStatus = 3; //下一个字符为空格时，意味着数据结束，跳转下一步骤
                if((*(pdat+iCount+1) < 0x30) || (*(pdat+iCount+1) > 0x39)) stepStatus = 3;
              //  PrintMesgStr("GetToalItem: stepStatus: %d, iCount: %d\n", stepStatus, iCount);
              //  PrintMesgStr("GetTotalItem: copy valid data...\n");
                ascllbuff[ascllbuffOffset] = *(pdat+iCount);             
                ascllbuffOffset++;
                iCount++;
                break;
            case 3://process the data, and reset stepstatus
          //  PrintMesgStr("GetToalItem: stepStatus: %d, iCount: %d\n", stepStatus, iCount);
            // PrintMesgStr("item raw data: ");
            //     for(int ii=0; ii<7;ii++)
            //     {
            //         PrintMesgStr("%2x ", ascllbuff[ii]);
            //     }
            //     PrintMesgStr("\n");
            //     PrintMesgStr("GetTotalItem: atoi...\n");
                itemCount = atoi((const char*)ascllbuff);
                stepStatus = 4;
                break;
            case 4: //
                stepStatus = 0;
                break;
            default:
                break;
        } // switch end
    } // while end
    return itemCount; //返回小票中的条码合计
}

//获取小票信息中总金额
double GetBillTotalPrice(const uint8_t *pdat)
{
    uint16_t iCount=0;
    uint8_t stepStatus = 0;
    int8_t ascllbuff[7];
    uint16_t ascllbuffOffset=0;
    double totalPrice = 0;
   // PrintMesgStr("GetToalItem running...\n");
    while(stepStatus<4) //5步完成数据检索
    {
        if(iCount >=SOCKETBUFFSIZE) 
        {
            stepStatus = 0; //超出缓冲区
            PrintMesgStr("[ERROR] 小票数据检索完成，总价没有找到\n");
            WriteMessage2Errorlog("小票数据检索完成，总价没有找到\n");
            break;
        }
        switch(stepStatus)
        {
            case 0: //初始化，准备就绪
           // PrintMesgStr("GetToalItem: stepStatus: %d, iCount: %d\n", stepStatus, iCount);
                iCount = 0;
                ascllbuffOffset = 0;
                totalPrice = 0;
                memset(ascllbuff, 0, sizeof(ascllbuff));
                stepStatus = 1;              
                break;
            case 1: // search and locate  
               // PrintMesgStr("GetToalItem: stepStatus: %d, iCount: %d\n", stepStatus, iCount);
                if((*(pdat+iCount) == 0xD3) && (*(pdat+iCount+1) == 0xA6) && \
                (*(pdat+iCount+2) == 0xCA) && (*(pdat+iCount+3) == 0xD5) && \
                (*(pdat+iCount+4) == 0xBD) && (*(pdat+iCount+5) == 0xF0) && \
                (*(pdat+iCount+6) == 0xB6) && (*(pdat+iCount+7) == 0xEE) && \
                (*(pdat+iCount+8) == 0x3A))
                { // FIND “应收金额:”字符
               //     PrintMesgStr("GetToalItem: find flag!\n");
                    iCount +=8;
                    stepStatus = 2;
                }
                iCount++;
                break;
            case 2: //copy valid data
                if((*(pdat+iCount)) == 0x20) //有空格就跳过空格
                {
                    iCount++;
                    break;
                }
                //if((*(pdat+iCount+1) == 0x0A)) stepStatus = 3; //下一个字符为空格时，意味着数据结束，跳转下一步骤
                if((*(pdat+iCount+1) < 0x30) || (*(pdat+iCount+1) > 0x39)) 
                {
                    if(*(pdat+iCount+1) != 0x2E) stepStatus = 3;
                }
              //  PrintMesgStr("GetToalItem: stepStatus: %d, iCount: %d\n", stepStatus, iCount);
              //  PrintMesgStr("GetTotalItem: copy valid data...\n");
                ascllbuff[ascllbuffOffset] = *(pdat+iCount);             
                ascllbuffOffset++;
                iCount++;
                break;
            case 3://process the data, and reset stepstatus
          //  PrintMesgStr("GetToalItem: stepStatus: %d, iCount: %d\n", stepStatus, iCount);
                // PrintMesgStr("Price raw data: ");
                // for(int ii=0; ii<7;ii++)
                // {
                //     PrintMesgStr("%2x ", ascllbuff[ii]);
                // }
                // PrintMesgStr("\n");
                totalPrice = atof((const char*)ascllbuff);
               // PrintMesgStr("GetTotalPrice: atof... price: %.2f\n", totalPrice);
                stepStatus = 4;
                break;
            case 4: //
                stepStatus = 0;
                break;
            default:
                break;
        } // switch end
    } // while end
    return totalPrice; //返回小票中的金额合计
}

//读取文件转换到相应的结构体中
YANINFO *ConvertFile2Struc(const uint8_t *pbuff, const off_t size, const size_t totalItem)
{
    uint16_t item = 0;
    uint8_t stepStatus = 0;
    uint8_t eanoffset = 0;
    uint8_t priceoffset = 0;
    off_t buffoffset = 0;
    if(totalItem <=0) 
    {
        PrintMesgStr("[ERROR] 未读取到有效的记录（要求至少有一条记录），请检查yan.csv文件\n");
        WriteMessage2Errorlog("[ERROR] 未读取到有效的记录（要求至少有一条记录），请检查yan.csv文件\n");
        exit(EXIT_FAILURE);
    }
    size_t mallocSize = (sizeof(YANINFO)) * totalItem;
    YANINFO *ptryaninfo = NULL;
    ptryaninfo = (YANINFO (*))malloc(mallocSize);
    if(ptryaninfo == NULL) 
    {
        PrintMesgStr("[ERROR] 申请yaninfo内存空间失败\n");
        WriteMessage2Errorlog("申请yaninfo内存空间失败\n");
        return 0;
    }
    memset(ptryaninfo, 0, (sizeof(YANINFO) * totalItem)); 
    while((stepStatus < 5) && (buffoffset < size)) //将数据写入结构体中
    {
        switch(stepStatus)
        {
            case 0: //初始化
                eanoffset = 0;
                priceoffset = 0;
                stepStatus = 1;
                break;
            case 1: //读条码
                if(*(pbuff+buffoffset) == '#') //注释掉的行
                {
                   stepStatus = 4; //处理#开头的行
                   break;
                }
                if(*(pbuff+buffoffset) == 0x0A)
                {
                    buffoffset++;
                    break; 
                }
                if((*(pbuff+buffoffset) >= '0') && (*(pbuff+buffoffset) <= '9'))
                {
                    if(eanoffset < 13) //防越界，条码小于13位
                    {
                     (ptryaninfo+item)->ean13[eanoffset] = *(pbuff+buffoffset);
                     eanoffset++;
                    }
                    
                    
                }
                if(*(pbuff+buffoffset) == ',')
                {
                    stepStatus = 2;
                   
                }
                
                buffoffset++;
                break;

            case 2: //读价格
                if(((*(pbuff+buffoffset) >= '0') && (*(pbuff+buffoffset) <= '9')) || (*(pbuff+buffoffset) == '.'))
                {
                    if(priceoffset < 7) //防越界，价格小于7位
                    {
                    (ptryaninfo+item)->price[priceoffset] = *(pbuff+buffoffset);
                    
                    priceoffset++;
                    }
                }
                if(*(pbuff+buffoffset) == ',') //读取到价格数据后面的,号，
                {
                    stepStatus = 3;               
                }
                
                buffoffset++;
                break;

            case 3://读备注
                if((*(pbuff+buffoffset) == 0x0A))
                {
                    if((buffoffset+1) < size) //不是文件尾
                    {
                        if((*(pbuff+buffoffset+1) >= '0') && (*(pbuff+buffoffset+1) <= '9'))
                        { //下一个字符是0x0A,再下一个字符是数字，认为还有新数据
                            
                            stepStatus = 0;
                            item++;         
                        }
                    }

                }
                buffoffset++;
                break;

            case 4: //处理#开头的行数据
                if((*(pbuff+buffoffset) == 0x0A))
                {
                   if((buffoffset+1) < size) //不是文件尾
                    {
                        if((*(pbuff+buffoffset+1) >= '0') && (*(pbuff+buffoffset+1) <= '9'))
                        { //下一个字符是0x0A,再下一个字符是数字，认为还有新数据       
                            stepStatus = 0;       
                        }
                    } 
                    else 
                    {
                        PrintMesgStr("已经读到文件尾了\n");
                    }
                }
                buffoffset++;
                break;

            default:
                break;

        } //switch end
    } // while end
    item++;
    return ptryaninfo;
}

//读取烟文件中的条码数量
int16_t GetYanFileItem(const uint8_t *pbuff, const off_t size)
{
    uint16_t item = 0;
    uint8_t stepStatus = 0;
    uint8_t eanoffset = 0;
    uint8_t priceoffset = 0;
    off_t buffoffset = 0;
    while((stepStatus < 5) && (buffoffset < size)) //将数据写入结构体中
    {
        switch(stepStatus)
        {
            case 0: //初始化
                eanoffset = 0;
                priceoffset = 0;
                stepStatus = 1;
                break;
            case 1: //读条码
                if(*(pbuff+buffoffset) == '#') //注释掉的行
                {
                   stepStatus = 4; //处理#开头的行
                   break;
                }
                if(*(pbuff+buffoffset) == 0x0A)
                {
                    buffoffset++;
                    break; 
                }
                if((*(pbuff+buffoffset) >= '0') && (*(pbuff+buffoffset) <= '9'))
                {
                    eanoffset++;
                }
                if(*(pbuff+buffoffset) == ',')
                {
                    stepStatus = 2;   
                }
                
                buffoffset++;
                
                break;
            case 2: //读价格
                if(((*(pbuff+buffoffset) >= '0') && (*(pbuff+buffoffset) <= '9')) || (*(pbuff+buffoffset) == '.'))
                {
                    priceoffset++;
                }
                if(*(pbuff+buffoffset) == ',') //读取到价格数据后面的,号，
                {
                    stepStatus = 3;               
                }
                
                buffoffset++;
                break;
            case 3://读备注
                if((*(pbuff+buffoffset) == 0x0A))
                {
                    if((buffoffset+1) < size) //不是文件尾
                    {
                        if((*(pbuff+buffoffset+1) >= '0') && (*(pbuff+buffoffset+1) <= '9'))
                        { //下一个字符是0x0A,再下一个字符是数字，认为还有新数据       
                            stepStatus = 0;
                            item++;         
                        }
                    }
                }
                buffoffset++;
                break;

            case 4: //处理#开头的行数据
                if((*(pbuff+buffoffset) == 0x0A))
                {
                   if((buffoffset+1) < size) //不是文件尾
                    {
                        if((*(pbuff+buffoffset+1) >= '0') && (*(pbuff+buffoffset+1) <= '9'))
                        { //下一个字符是0x0A,再下一个字符是数字，认为还有新数据       
                            stepStatus = 0;       
                        }
                    } 
                    else 
                    {
                        PrintMesgStr("已经读到文件尾了\n");
                    }
                }
                buffoffset++;
                break;

            default:
                break;
        } //switch end
    } // while end
    item++; 
    return item;
}

//读取电话号码文件内容，并转为二维数组
int16_t GetMemberItemCount(const uint8_t *pbuff, const off_t file_size)
{
    int16_t item = 0;
    uint8_t stepStatus = 0;
    uint8_t teloffset = 0;
    off_t buffoffset = 0;
    while((stepStatus < 3) && (buffoffset < file_size)) //读数据到文件最后
    {
        switch(stepStatus)
        {
            case 0: //初始化
                teloffset = 0;
                stepStatus = 1;
                break;
            case 1: //读号码
                if(*(pbuff+buffoffset) == 0x0A)
                {
                    buffoffset++;
                    break; 
                }
                if((*(pbuff+buffoffset) >= '0') && (*(pbuff+buffoffset) <= '9'))
                {
                    //增加指针值获取的
                    teloffset++;
                }
                if(*(pbuff+buffoffset) == ',')
                {
                    stepStatus = 2;   
                }
                
                buffoffset++;
                break;
            case 2://判断是否还有下一行
                if((*(pbuff+buffoffset) == 0x0A))
                {
                    if((buffoffset+1) < file_size) //不是文件尾
                    {
                        if((*(pbuff+buffoffset+1) >= '0') && (*(pbuff+buffoffset+1) <= '9'))
                        { //下一个字符是0x0A,再下一个字符是数字，认为还有新数据       
                            stepStatus = 0;
                            item++;         
                        }
                    }
                }
                buffoffset++;
                break;
            default:
                break;
        } //switch end
    } // while end 
   // item++;
    return item;
}

//获取电话号码的文件的有多少行电话号码
TEL *GetMemberItemContent(const uint8_t *pbuff, const off_t file_size)
{
    uint16_t item = 0;
    uint8_t stepStatus = 0;
    uint8_t teloffset = 0;
    off_t buffoffset = 0;
    uint16_t totalItem =0;
    totalItem =  GetMemberItemCount(pbuff, file_size);  
    if(totalItem <=0) 
    {
        PrintMesgStr("[ERROR] 未读取到有效的记录（要求至少有一条记录），请检查tel.csv文件\n");
        WriteMessage2Errorlog("[ERROR] 未读取到有效的记录（要求至少有一条记录），请检查tel.csv文件");
        exit(EXIT_FAILURE);
    }
    size_t mallocSize = (sizeof(TEL)) * totalItem;
    TEL *ptrtel = NULL;
    ptrtel = (TEL(*))malloc(mallocSize); 
    if(ptrtel == NULL)
    {
        PrintMesgStr("[ERROR] 申请ptrtel内存空间失败\n");
        WriteMessage2Errorlog("申请ptrtel内存空间失败\n");
        return 0;
    }
    memset(ptrtel, 0, sizeof(TEL) * totalItem);
    while((stepStatus < 3) && (buffoffset < file_size)) //读数据到文件最后
    {
        switch(stepStatus)
        {
            case 0: //初始化
                teloffset = 0;
                stepStatus = 1;
                break;
            case 1: //读号码
                if(*(pbuff+buffoffset) == 0x0A)
                {
                    buffoffset++;   
                    break; 
                }
                if((*(pbuff+buffoffset) >= '0') && (*(pbuff+buffoffset) <= '9'))
                {
                    //增加指针值获取的
                    if(teloffset < 11)//防越界，号码小于11位
                    {
                        (ptrtel+item)->tel[teloffset]  = *(pbuff+buffoffset);
                        teloffset++;
                    }
                    
                }
                if(*(pbuff+buffoffset) == ',')
                {
                    stepStatus = 2;   
                }
                
                buffoffset++;
                break;
            case 2://判断是否还有下一行
                if((*(pbuff+buffoffset) == 0x0A))
                {
                    if((buffoffset+1) < file_size) //不是文件尾
                    {
                        if((*(pbuff+buffoffset+1) >= '0') && (*(pbuff+buffoffset+1) <= '9'))
                        { //下一个字符是0x0A,再下一个字符是数字，认为还有新数据       
                            stepStatus = 0;
                            item++;         
                        }
                    }
                }
                buffoffset++;
                break;
            default:
                break;
        } //switch end
    } // while end
   // item++; 
    return ptrtel;
}

//返回匹配数量
//参数1：指向小票数据的指针
//参数2：指向烟条码数组
uint16_t MatchEAN13CODE(const BILLINFO *pbill, const YANINFO *pyaninfo)
{
    keyOrder = 0; //开始传输条码时，置0，开始累加
    int16_t result = 0;
    uint16_t billTotalItem = 0;
    billTotalItem = (pbill->totalItem); 
    //PrintMesgStr("%s: billTotalItem: %d\n", __func__, billTotalItem);
    int16_t yanTotalItem = 0;
    uint16_t machItem = 0; //记录匹配数
    double billtotalPrice = pbill->totalPrice;
    double yantotalPrice = 0; 
    uint16_t itemCount =0; //记录匹配该条码的数量
    //extern uint16_t quantity;
    yanTotalItem = quantity;  
    PrintMesgStr("[NOTICE] 开始传输匹配商品信息\n");
    // DisplayTotalCash(billtotalPrice); //让键盘显示屏显示小票总金额
    for(uint16_t billItem=0; billItem<billTotalItem; billItem++)
    {
        for(uint16_t yanItem=0; yanItem<yanTotalItem; yanItem++)
        {
            result = memcmp(((pbill->itemInfo)+billItem)->ean13Code, (pyaninfo+yanItem)->ean13, _EANCODEMAX);
            // for(uint16_t ii=0; ii<13; ii++)
            // {
            //     PrintMesgStr("%02x <====> %02x\n", ((pbill->itemInfo)+billItem)->ean13Code[ii], ((*pyaninfo)+yanItem)->ean13[ii]);
            // }
            if(result ==0) //如果匹配
            {   
                machItem++;
                itemCount = ((pbill->itemInfo)+billItem)->quantity;
                do
                { //至少循环一次
                    itemCount--;
                    for(uint8_t loop=0; loop<13; loop++)
                    {//将匹配的条码写入新的MSG结构体中，等待通过USBHID发送
                        if(((pbill->itemInfo)+billItem)->ean13Code[loop] == '\0') break; //条码小于13位时，提前结束循环
                        TransferUSBHIDKey(USBHIDdat_MSG, ((pbill->itemInfo)+billItem)->ean13Code[loop]);                   
                    }                
                     
                    TransferUSBHIDKey(USBHIDdat_MSG, USBHIDKEY_CONFIRM);
                    yantotalPrice += atof((const char*)((pyaninfo+yanItem))->price); //对烟的条码金额进行累加
                }while(itemCount > 0);
            }
             
        }//yanItem for end
    } //billItem for end
    PrintMesgStr("[NOTICE] 匹配商品共计：[ %d ]\n", machItem);
    double othertotalPrice = 0;   
    othertotalPrice = billtotalPrice - yantotalPrice;  //获取其他金额的数值，其他金额中含有小数点
    if((GetMapaiStatus() ==0) && (othertotalPrice > 0.0)) //获取码牌机状态，如果不在线，发送激活数据，如果在线，直接发送金额数据
    {//如果没有通过USB HID发送的数据，先通过USB HID发送数据000，以激活码牌机响应     
        PrintMesgStr("[WARNING] 码牌机状态[离线]，发送激活数据\n");
        MSG* activeMsg = (MSG*)malloc(sizeof(MSG) + sizeof(uint8_t) * USBHIDKEYDATASIZE);
        if(activeMsg == NULL) { PrintMesgStr("[ERROR] 申请activeMsg内存空间失败\n"); WriteMessage2Errorlog("申请activeMsg内存空间失败\n");}
        activeMsg->fd = USBHIDFD;
        for(uint16_t loopCount=0; loopCount<1; loopCount++) 
        { //在模拟键盘发送其他金额含小数点时，先用USB的模式发送000并回车，激活码牌机
            TransferUSBHIDKey(activeMsg, USBHIDKEY_0);
        }  
        TransferUSBHIDKey(activeMsg, USBHIDKEY_CONFIRM);  
        free(activeMsg); 
    }
    
    PrintMesgStr("[NOTICE] 总金额[ %.2f ]  卷烟[ %.2f ]  其他商品[ %.2f ]\n", billtotalPrice, yantotalPrice ,othertotalPrice);
    //对其他金额大于999的情况进行处理
    if(othertotalPrice > 999)
    {
        int loopMod = 0; //对金额中进行判断有多少个999，因码牌机最大支持单笔999元交易
        loopMod = ((int)othertotalPrice) / 999; //当前其他金额中，有多少个999金额
        othertotalPrice = othertotalPrice - (loopMod * 999); //得到减去多个999后的金额
        MSG* pre999MSG = (MSG*)malloc(sizeof(MSG) + sizeof(uint8_t) * USBHIDKEYDATASIZE);
        if(pre999MSG == NULL) { PrintMesgStr("[ERROR] 申请pre999MSG struct空间失败\n"); WriteMessage2Errorlog("申请pre999MSG struct空间失败\n"); }
        pre999MSG->fd = USBHIDFD;
        PrintMesgStr("[NOTICE] 正在对金额大于999的进行金额拆分处理\n");
        while(loopMod--)
        {
            for(uint16_t loopCount=0; loopCount<3; loopCount++)
            {
                TransferUSBHIDKey(pre999MSG, USBHIDKEY_9); 
             
            }
            TransferUSBHIDKey(pre999MSG, USBHIDKEY_CONFIRM);  //确认 
            
        }
        free(pre999MSG);
        // PrintMesgStr("[NOTICE] 金额拆分处理完成\n");
    }
    if(othertotalPrice > 0)
    {    
        //发送其他金额数据
        // PrintMesgStr("[notice] othertotalPrice: %f\n", othertotalPrice);
        MSG* ttyS0_tmp = (MSG*)malloc(sizeof(MSG) + sizeof(uint8_t) * MAPAIKEYDATASIZE);
        if(ttyS0_tmp == NULL) { PrintMesgStr("[ERROR] 申请ttyS0_tmp MSG struct空间失败\n"); WriteMessage2Errorlog("申请ttyS0_tmp MSG struct空间失败\n");}
        MSG* ttyS0_dat = (MSG*)malloc(sizeof(MSG) + sizeof(uint8_t) * MAPAIKEYDATASIZE);
        if(ttyS0_dat == NULL) { PrintMesgStr("[ERROR] 申请ttyS0_dat MSG struct空间失败\n"); WriteMessage2Errorlog("申请ttyS0_dat MSG struct空间失败\n");}
        ttyS0_dat->fd = ttyS0FD;
        ttyS0_tmp->fd = ttyS0FD;
        ttyS0_dat->len = sprintf((char*)ttyS0_dat->buff, "%.2f", othertotalPrice);
        ttyS0_tmp->len = ttyS0_dat->len;
        for(uint8_t ii=0; ii<ttyS0_dat->len; ii++)
        {
            // PrintMesgStr("len=%d, \ti=%d,\tdat=%x\n", ttyS0_dat.len, ii, ttyS0_dat.buff[ii]);
            //当小数点后2位是0时，不输出，跳过后面的数据
            if((ttyS0_dat->buff[ii] == 0x2E) && (ttyS0_dat->buff[ii+1] == 0x30) && (ttyS0_dat->buff[ii+2] == 0x30)) 
            {
                // PrintMesgStr("[NOTICE] linux ------- mapai 非卷烟金额数据格式 xx.00\n");
                break;
            }
            if((ttyS0_dat->len - 1) == ii)
            {
                if(ttyS0_dat->buff[ii] == 0x30) 
                {//数据最后一位是0时，跳过，不向码牌机输出
                    // PrintMesgStr("[NOTICE] linux ------- mapai 非卷烟金额数据格式 x.x0\n");
                    break; 
                }
            }

            TrasferMatchKey(ttyS0_tmp, ttyS0_dat->buff[ii]);
          
        }
        TrasferMatchKey(ttyS0_tmp, KEY_CONFIRM);//按下确认,发送函数中，已有延时
        free(ttyS0_tmp);
        free(ttyS0_dat);
    } 
    
    // PrintMesgStr("[NOTICE] 码牌机数据已全部传输完成\n");
    return machItem;
}

//传输按键数据
uint16_t TrasferMatchKey(void *msg, const int8_t dat)
{ 
    int8_t keyvalue=0;
    switch(dat)
    {
        case 0x2E:
            keyvalue = KEY_DOT;
            break;
        case 0x30:
            keyvalue = KEY_0;
            break;
        case 0x31:
            keyvalue = KEY_1;
            break;
        case 0x32:
            keyvalue = KEY_2;
            break;
        case 0x33:
            keyvalue = KEY_3;
            break;
        case 0x34:
            keyvalue = KEY_4;
            break;
        case 0x35:
            keyvalue = KEY_5;
            break;
        case 0x36:
            keyvalue = KEY_6;
            break;
        case 0x37:
            keyvalue = KEY_7;
            break;
        case 0x38:
            keyvalue = KEY_8;
            break;
        case 0x39:
            keyvalue = KEY_9;
            break;
        case 0x17:
            keyvalue = KEY_CONFIRM;
            break;
        default:
            break;
    }
    
    GenerateKeyPressMsg(msg, keyvalue);
    TTYtransferDat(msg);
    usleep(29000);//键按下延时50ms,以防时间太短，码牌机误认为干扰，将其丢弃
    GenerateKeyReleaseMsg(msg, keyvalue);   
    TTYtransferDat(msg);
    usleep(10000);
    return 0;
}

//分析按键数据
void AnalysisKEYBOARDCommand(const uint8_t *pdat)
{
    uint16_t ii = 0;
    if(*(pdat+0) == 0x02) //02开头的数据包
    {
        memset(&keyCommand, 0, sizeof(keyCommand));
        keyCommand.head = *(pdat+0);
        keyCommand.len = (uint16_t)*(pdat+1);
        keyCommand.len <<= 8;
        keyCommand.len |= (uint16_t)*(pdat+2);
        keyCommand.order = *(pdat+3);
        keyCommand.mode = *(pdat+4);
        for(ii=0; ii<keyCommand.len; ii++) //有效数据，包括前面包序和类型2个字节，不包含结束符0x03和校验位
        {
            keyCommand.dat[ii] = *(pdat+3+ii);
        }
        keyCommand.checksum = *(pdat+4+keyCommand.len);
    }

    if(*(pdat+0) == 0x06) //02开头的数据包
    {
        memset(&keyCommand, 0, sizeof(keyCommand));
        keyCommand.head = *(pdat+0);
        keyCommand.len = (uint16_t)*(pdat+2);
        keyCommand.len <<= 8;
        keyCommand.len |= (uint16_t)*(pdat+3);
        keyCommand.order = *(pdat+4);
        keyCommand.mode = *(pdat+5);
        for(ii=0; ii<keyCommand.len; ii++) //有效数据，包括前面包序和类型2个字节，不包含结束符0x03和校验位
        {
            keyCommand.dat[ii] = *(pdat+4+ii);
        }
        keyCommand.checksum = *(pdat+5+keyCommand.len);
    }
}


//生成获取USB HID 芯片版本、状态等信息
void GenerateUSBHIDCmdGetInfoMsg(void *msg)
{
    pthread_mutex_lock(&mtxUSBdat);
    MSG *pmsg = (MSG*)msg;
    USBHID usbKey;
    usbKey.head1 = 0x57;
    usbKey.head2 = 0xab;
    usbKey.addr = 0x00;
    usbKey.command = 0x01;
    usbKey.len = 0x00;
    usbKey.sum = 0x03;
    pmsg->len = 0x06;
    // CP usbhid DAT TO MSG->BUFF
    uint8_t *pusbKey = (uint8_t*)&usbKey;
    for(uint8_t ii=0; ii<5; ii++) //复制前5个字节，中间有DAT[]区，要跳过
    {
        pmsg->buff[ii] = *(pusbKey+ii);
    }
    pmsg->buff[5] = usbKey.sum;
    pthread_mutex_unlock(&mtxUSBdat);
}

//生成USB HID 复位信息
void GenerateUSBHIDResetMsg(void *msg)
{
    pthread_mutex_lock(&mtxUSBdat);
    MSG *pmsg = (MSG*)msg;
    USBHID usbKey;
    usbKey.head1 = 0x57;
    usbKey.head2 = 0xab;
    usbKey.addr = 0x00;
    usbKey.command = 0x0F;
    usbKey.len = 0x00;
    usbKey.sum = 0x11;
    pmsg->len = 0x06;
    // CP usbhid DAT TO MSG->BUFF
    uint8_t *pusbKey = (uint8_t*)&usbKey;
    for(uint8_t ii=0; ii<5; ii++)//复制前5个字节，中间有DAT[]区，要跳过
    {
        pmsg->buff[ii] = *(pusbKey+ii);
    }
    pmsg->buff[5] = usbKey.sum;
    pthread_mutex_unlock(&mtxUSBdat);
}

//向码牌机发送会员号码, 参数1，数据，  参数2，那个会员
void TransferMembers(void *msg)
{
    uint16_t telitem = GetMemberOrder();

    for(uint16_t ii=0; ii<11; ii++)
    {
         
        TransferUSBHIDKey(msg, (ptel+telitem)->tel[ii]);
    }
   
    TransferUSBHIDKey(msg, USBHIDKEY_CONFIRM);
    
}

//获取小票上的所有信息
//58mm的小票纸，每行共32个字符，以下为字符占用情况

// 1-2  3    4-----16      17-------32 
// | |   |    \   /         \      /
// \/    |     \ /           \    /
//序号  特价*  商品条码      商品名称

// 1----3  4-----16   17-18   19-----25   26------32
// \   /    \    /    \   /    \     /     \      /
//  \ /      \  /      \ /      \   /       \    /
//  空       规格      数量      单价         小计
uint16_t AnalysisBill(const uint8_t *pdat,  BILLINFO *pbill)
{
    uint16_t iCount = 0;  //指针偏移
    uint8_t stepStatus = 0; //当前解析的步骤和进度
    BillAnalysisStruct* billAnaysisPtr = NULL; // 定义小票解析数据结构，直接赋值指针
    int ofset = 0; //读取数据时，偏移量
    int indexNum = 0; //小票商品的条序号 
    while(stepStatus < 6)
    {
        if(iCount >=SOCKETBUFFSIZE) 
        {
            stepStatus = 0; //超出缓冲区
            PrintMesgStr("[ERROR] 缓冲区溢出，该数据不是有效的小票数据\n");
            WriteMessage2Errorlog("缓冲区溢出，该数据不是有效的小票数据\n");
            break;
        }
        switch(stepStatus)
        {
            case 0: //初始化
                iCount = 0;
                ofset = 0;
                stepStatus = 1;
                break;
            
            case 1://查找 单号：
                if((*(pdat+iCount) == 0xB5) && (*(pdat+iCount+1) == 0xA5) && \
                (*(pdat+iCount+2) == 0xBA) && (*(pdat+iCount+3) == 0xC5) && \
                (*(pdat+iCount+4) == 0x3A))
                { //已找到（单号：）字符
                   // PrintMesgStr("[debug]: step 1, find bill id\n");
                    iCount+=5; //跳过检查的字符，指向单号：后面的字符
                    for(ofset=0; ofset<16; ofset++) //开始读取单号
                    {
                      //  PrintMesgStr("[debug]: step 1, bill id read......\n");
                        if(*(pdat+iCount+ofset) == 0x20) //提前遇到0x20，认为单号结束，
                        {          
                            
                            break; //结束循环读取
                        }
                        else
                        {   //获取单号
                            pbill->billSN[ofset] = *(pdat+iCount+ofset);
                            
                        }
                    }
                   // PrintMesgStr("[debug]: step 1, bill id read done\n");
                    stepStatus++; //进入下一状态
                    iCount += (ofset+1);
                    pbill->billSN[ofset] = '\0'; //在读了后的数组添加结束符
                    format_string((char*)pbill->billSN); //单号16位的话，变15位
                }
                else
                {
                    iCount++;
                }
                break;

            case 2: //定位条码数据开始处,自----------------字符后面开始读取
                
                if((*(pdat+iCount) == 0x2D) && (*(pdat+iCount+1) == 0x2D) && \
                (*(pdat+iCount+2) == 0x2D) && (*(pdat+iCount+3) == 0x2D) && \
                (*(pdat+iCount+4) == 0x2D) && (*(pdat+iCount+5) == 0x2D) && \
                (*(pdat+iCount+6) == 0x2D) && (*(pdat+iCount+7) == 0x2D) && \
                (*(pdat+iCount+8) == 0x0A))
                { // FIND “-------------0x0A”字符
                    // PrintMesgStr("[debug]: step 2\n");
                    iCount +=9; //skip all character, point new row head
                    stepStatus++; //进入下一状态                    
                }
                else
                {   //否则偏移++，继续查找
                    iCount++;
                }
                break;
            case 3: //判断数据是否有效
                //判断当前数据是否有效
                if((*(pdat+iCount) == 0x2D) && (*(pdat+iCount+1) == 0x2D) && (*(pdat+iCount+2) == 0x2D) && (*(pdat+iCount+3) == 0x2D) )
                { //连续3个---符（0x2d），则判断为结束
                    stepStatus = 5; //跳转到第5步，按小票解析结束，继续处理收尾，获取总金额，总条目 等
                }
                else if(*(pdat+iCount) >= 0x31) //有效
                {
                    stepStatus++; //进入下一状态
                }
                else 
                {
                    iCount+=32; //无有效数据时，直接跳到下一行首继续，每行共32个字符+1个0x0A字符，
                }
                break;
            case 4: //读取小票一行的数据，条码、品名、规格、数量、单价、小计信息
                billAnaysisPtr = (BillAnalysisStruct*)(pdat+iCount);
                //读取商品序号
                char num[3] = {0,0,0};
                num[0] = billAnaysisPtr->num[0];
                num[1] = billAnaysisPtr->num[1];
                num[2] = '\0';
                indexNum = atoi((const char*)num);
                pbill->itemInfo[indexNum-1].serialNum = indexNum;
                // pbill->itemInfo[] 
                //读取条码
                for(ofset=0; ofset<13;ofset++)
                {
                    pbill->itemInfo[indexNum-1].ean13Code[ofset] = billAnaysisPtr->en13code[ofset];
                }
                pbill->itemInfo[indexNum-1].ean13Code[ofset] = '\0';
                
                 //读取商品名称
                for(ofset=0; ofset<16;ofset++)
                {   
                    pbill->itemInfo[indexNum-1].nameStr[ofset] = billAnaysisPtr->name[ofset];
                }
                pbill->itemInfo[indexNum-1].nameStr[ofset] = '\0';
                DeleteStrSpaceAtHead(pbill->itemInfo[indexNum-1].nameStr, 16);
                //读取规格信息
                for(ofset=0; ofset<13;ofset++)
                {
                    pbill->itemInfo[indexNum-1].contex[ofset] = billAnaysisPtr->contex[ofset];
                }
                pbill->itemInfo[indexNum-1].contex[ofset] = '\0';
                DeleteStrSpaceAtHead(pbill->itemInfo[indexNum-1].contex, 16);
                //读取数量
                char tmpQuantityBuff[3] = {0,0,0};
                tmpQuantityBuff[0] = billAnaysisPtr->quantity[0];
                tmpQuantityBuff[1] = billAnaysisPtr->quantity[1];
                tmpQuantityBuff[2] = '\0';    
                pbill->itemInfo[indexNum-1].quantity = atoi((const char*)tmpQuantityBuff);
               
                //读取单价
                char tmpPriceBuff[8] = {0,0,0,0,0,0,0,0};
                for(ofset=0; ofset<7; ofset++)
                {
                    tmpPriceBuff[ofset] = billAnaysisPtr->price[ofset];
                }
                tmpPriceBuff[ofset] = '\0';
                pbill->itemInfo[indexNum-1].price = atof((const char*)tmpPriceBuff);

                //读取小计
                uint8_t tmpSubTotalBuff[8] = {0,0,0,0,0,0,0,0};
                for(ofset=0; ofset<7; ofset++)
                {
                    tmpSubTotalBuff[ofset] = billAnaysisPtr->subtotal[ofset];
                }
                tmpSubTotalBuff[ofset] = '\0';
                pbill->itemInfo[indexNum-1].subTotal = atof((const char*)tmpSubTotalBuff);
                iCount+=sizeof(BillAnalysisStruct); //跳过本条商品的所有数据段，进入下一个商品信息行首搜索
                stepStatus++; //进入下一状态

                break;
                
            case 5: //继续查找新的条码或者结束的判断
                if((*(pdat+iCount) == 0x2D) && (*(pdat+iCount+1) == 0x2D) && (*(pdat+iCount+2) == 0x2D) && (*(pdat+iCount+3) == 0x2D))
                { //连续4个----符（0x2d），则判断为结束
                    //获取小票中总金额
                    pbill->totalPrice = GetBillTotalPrice(pdat);
                    //获取小票中总条目
                    pbill->totalItem = GetBillTotalItem(pdat);
                    iCount+=33;//跳过本行
                    stepStatus++; //进入下一状态
                    //此步已得知小票上数据结束了
                }
                else if((*(pdat+iCount+3) == 0xD4) && (*(pdat+iCount+4) == 0xAD) && (*(pdat+iCount+5) == 0xBC) && (*(pdat+iCount+6) == 0xDB))
                { //skip 3个字符后，查看是否是 “原价” 两个字的GB2312编码，是就跳过后面的字符，直到0X0A时，指向下一行
                    for(ofset=0; ofset<32; ofset++)
                    {
                       if(*(pdat+iCount+ofset) == 0x0A) break;  
                    }
                    iCount+=ofset+1; //将II的偏移值赋给iCount;目的是指向小票的下一行数据   
                    // 在此步等待下一次工作状态循环，如果前2种可能都不是，则跳转到第3步，继续下一行数据分析解析
                }
                else
                {
                    
                    stepStatus = 3;  //开始新行数据分析   数字勿修改
                }
                break;
            
            case 6:            
                break;
            default:
                break;

        } // switch end
    } // while end
    return indexNum;
}

//删除字符串头部空格
uint16_t DeleteStrSpaceAtHead(uint8_t* ptrSrc,  const uint16_t strlen)
{
    if(*ptrSrc == '\0') return 0;
    uint8_t* ptrTmp = (uint8_t*)malloc(strlen);
    if(ptrTmp == NULL) //内存申请失败
    {
        PrintMesgStr("[ERROR] 删除字符串头部空格时，申请内存空间失败(DeleteStrSpaceAtHead)\n");
        WriteMessage2Errorlog("删除字符串头部空格时，申请内存空间失败(DeleteStrSpaceAtHead)\n");
        return 1;
    }
    memset(ptrTmp, 0 , strlen);
    uint16_t ofset = 0;
    uint16_t ii=0;
    for(ii=0; ii<strlen; ii++) //找出原字符串中字符的偏移位置
    {
        if(isspace(*(ptrSrc+ii)) !=0) //如果是空白符 
        {
            ofset++;
        }
        else
        {
             break;
        }
    }
    for(ii=0; ii<strlen; ii++) //从偏移处开始复制字符到临时缓冲区
    {
        if((ii+ofset) < strlen) 
        {
            *(ptrTmp+ii) = *(ptrSrc+ii+ofset);
        }
    }
    *(ptrTmp+ii) = '\0';//加上结尾符，并跳出循环
    strcpy((char*)ptrSrc, (char*)ptrTmp); //复制字符数据回原缓冲区
    free(ptrTmp); //删除申请的缓冲区
    return 0;
}
  
    
/*
total: 待显示浮点数
*/
void DisplayTotalCash(const double total)
{
    // LED屏显示共8个位，只使用6位，以右对齐方式，左起第一和二空，第三位开始  AAA AAAAA
    // +---------------+
    // | A A B B B B.CC |
    // +--------------| 
    #define BASEADD 31 //A为键盘LED屏显示的起始位置
    #define OFSET 2 //偏移，指向B的位置
    #define disDatSize 54
    uint8_t disDat[disDatSize] = {0x02, 0x00, 0x31, 0x01, 0x1C, 0x8F, 0x2D, 0x29, 0x01, 0xC0, 
                        0x27, 0x01, 0x01, 0x2A, 0x01, 0x64, 0x29, 0x01, 0x40, 0x27, 
                        0x01, 0x01, 0x2A, 0x01, 0x64, 0x29, 0x0D, 0xC0, 0x00, 0x00, 
                        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 
                        0x27, 0x01, 0x01, 0x2A, 0x01, 0x64, 0x29, 0x01, 0x97, 0x2A, 
                        0x01, 0x64, 0x03, 0x71 }; //默认全0显示  LED显示位置自数组31个字节处开始，偏移7个字节，共8个字节
    double tol_part_a = 0.0; //保存整数部分数值
    double tol_part_b = 0.0; //保存小数部分数值
    double realtotal = 0;
    realtotal = round(total * 100) / 100.00; //保留DOUBLE的2位小数点
    tol_part_b = modf(realtotal, &tol_part_a); //分离小数的整数与小数
    uint8_t realBit[6] = {0,0,0,0,0,0};
    disDat[3] = GetKeyOrder(); //生成一个数据帧序
    realBit[0] = ((int)tol_part_a) / 1000;
    realBit[1] = (((int)tol_part_a)  % 1000) / 100;
    realBit[2] = ((((int)tol_part_a)  % 1000) % 100) /10;
    realBit[3] = ((((int)tol_part_a)  % 1000) % 100) %10;
    realBit[4] = ((int)((tol_part_b + 0.005) * 100)) / 10;
    realBit[5] = ((int)((tol_part_b + 0.005) * 100)) % 10;
    for(uint8_t ii=0; ii<6; ii++)
    { 
        if((ii == 5) && (realBit[ii] == 0)) break; //如何小数最后一位是0，则不显示
        if((ii == 4) && (realBit[ii] == 0) && (realBit[ii+1] == 0)) break; //如何小数最后2位都为0，则不显示
        switch(realBit[ii]) //将每位数值转为LED显示能显示的数值
        {
            case 0: //根据变量值（0-9）赋显示的值
                disDat[BASEADD+OFSET+ii] = DIS_LED_0;
                break;
            case 1: 
                disDat[BASEADD+OFSET+ii] = DIS_LED_1;
                break;
            case 2: 
                disDat[BASEADD+OFSET+ii] = DIS_LED_2;
                break;
            case 3: 
                disDat[BASEADD+OFSET+ii] = DIS_LED_3;
                break;
            case 4: 
                disDat[BASEADD+OFSET+ii] = DIS_LED_4;
                break;
            case 5: 
                disDat[BASEADD+OFSET+ii] = DIS_LED_5;
                break;
            case 6: 
                disDat[BASEADD+OFSET+ii] = DIS_LED_6;
                break;
            case 7: 
                disDat[BASEADD+OFSET+ii] = DIS_LED_7;
                break;
            case 8: 
                disDat[BASEADD+OFSET+ii] = DIS_LED_8;
                break;
            case 9: 
                disDat[BASEADD+OFSET+ii] = DIS_LED_9;
                break;
            default:
                break;
        }
    }
    disDat[36] |= 0X80; //给整数部分最后一位数字加上小数点,直接修改显示的缓冲区
    uint8_t analysisZero = 0; //分析数据中0的分布情况， 每位有非0数字时，对应的位置就置1，根据置1后位置的权重来决定该位是否要显示
    for(uint8_t ii=0; ii<sizeof(realBit)-2; ii++) //只分析整数部分，整数对应显示的千位在最左边
    {
        
        if(realBit[ii] >0) 
        {
            analysisZero <<= 1; //左移1位
            analysisZero |= 1;
        }
        else 
        {
            analysisZero <<= 1; //左移1位 
            analysisZero |= 0;
        } 
    }
    
        // 以XXXX.YY的浮点值来看，analysisZero值表示每位的0的位置，高位为0时，analysiszero值最大
        // if(analysisZero>=8) {}; //最高位非0时，不做处理 
    if((analysisZero>=4) && (analysisZero<8)) //整数最高1位为0，
    {
        disDat[31] = 0; //空
        disDat[32] = 0; //空
        disDat[33] = 0; //空   
    }
    if((analysisZero>=2) && (analysisZero<4)) //最高2位为0时
    {
        disDat[31] = 0; //空
        disDat[32] = 0; //空
        disDat[33] = 0; //空
        disDat[34] = 0; //空
    }
    if((analysisZero>=0) && (analysisZero<2))//最高3位为0时
    {
        disDat[31] = 0; //空
        disDat[32] = 0; //空
        disDat[33] = 0; //空
        disDat[34] = 0; //空
        disDat[35] = 0; //空
    } 
    uint8_t checksum = 0;
    for(uint8_t ii=0; ii<(disDatSize-1); ii++)
    {//计算除校验位以外的数据进行异或
        checksum ^= *(disDat+ii);
    }
    checksum ^= 0x02; //模拟码牌机发送数据到键盘，固定与0x02异或
    *(disDat+(disDatSize-1)) = checksum;
   
    MSG* KeyledMSG = malloc(sizeof(MSG) + sizeof(uint8_t) * disDatSize);
    if(KeyledMSG == NULL)
    {
        PrintMesgStr("[ERROR] 键盘显示屏发送数据时申请内存失败\n");
        WriteMessage2Errorlog("[ERROR] 键盘显示屏发送数据时申请内存失败\n");
        return;
    }
    KeyledMSG->fd = ttyUSBFD;
    KeyledMSG->len = disDatSize;
    memcpy(KeyledMSG->buff, disDat, disDatSize);
    TransferKeyBoardledDat(KeyledMSG);
    free(KeyledMSG);
}

/*
向键盘LED屏发送清屏指令
*/
void DisplayLEDClear()
{
    #define BASEADD 31 //A为键盘LED屏显示的起始位置
    #define OFSET 2 //偏移，指向B的位置
    #define disDatSize 54
    uint8_t disDat[disDatSize] = {0x02, 0x00, 0x31, 0x01, 0x1C, 0x8F, 0x2D, 0x29, 0x01, 0xC0, 
                        0x27, 0x01, 0x01, 0x2A, 0x01, 0x64, 0x29, 0x01, 0x40, 0x27, 
                        0x01, 0x01, 0x2A, 0x01, 0x64, 0x29, 0x0D, 0xC0, 0x00, 0x00, 
                        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 
                        0x27, 0x01, 0x01, 0x2A, 0x01, 0x64, 0x29, 0x01, 0x97, 0x2A, 
                        0x01, 0x64, 0x03, 0x71 }; //默认全0显示  LED显示位置自数组31个字节处开始，偏移7个字节，共8个字节
    disDat[3] = GetKeyOrder(); //生成一个数据帧序
    uint8_t checksum = 0;
    for(uint8_t ii=0; ii<(disDatSize-1); ii++)
    {//计算除校验位以外的数据进行异或
        checksum ^= *(disDat+ii);
    }
    checksum ^= 0x02; //模拟码牌机发送数据到键盘，固定与0x02异或
    *(disDat+(disDatSize-1)) = checksum;
    
    MSG* KeyledMSG = malloc(sizeof(MSG) + sizeof(uint8_t) * disDatSize);
    if(KeyledMSG == NULL)
    {
        PrintMesgStr("[ERROR] 键盘显示屏发送数据时申请内存失败\n");
        WriteMessage2Errorlog("[ERROR] 键盘显示屏发送数据时申请内存失败\n");
        return;
    }
    KeyledMSG->fd = ttyUSBFD;
    KeyledMSG->len = disDatSize;
    memcpy(KeyledMSG->buff, disDat, disDatSize);
    TransferKeyBoardledDat(KeyledMSG);
    free(KeyledMSG);
}


/*
向键盘LED屏发送时间显示
*/
void DisplayLEDTime()
{
    #define BASEADD 31 //A为键盘LED屏显示的起始位置
    #define disDatSize 54
    uint8_t disDat[disDatSize] = {0x02, 0x00, 0x31, 0x01, 0x1C, 0x8F, 0x2D, 0x29, 0x01, 0xC0, 
                        0x27, 0x01, 0x01, 0x2A, 0x01, 0x64, 0x29, 0x01, 0x40, 0x27, 
                        0x01, 0x01, 0x2A, 0x01, 0x64, 0x29, 0x0D, 0xC0, 0xCF, 0x00, 
                        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 
                        0x27, 0x01, 0x01, 0x2A, 0x01, 0x64, 0x29, 0x01, 0x97, 0x2A, 
                        0x01, 0x64, 0x03, 0x71 }; //默认全0显示  LED显示位置自数组31个字节处开始，偏移7个字节，共8个字节
    disDat[3] = GetKeyOrder(); //生成一个数据帧序
    time_t tim = time(NULL);
    struct tm *tm = localtime(&tim);
    uint8_t tmdatbuff[8] = {0,0,0,0,0,0,0,0};
    tmdatbuff[0] = tm->tm_hour / 10;
    tmdatbuff[1] = tm->tm_hour % 10;
    tmdatbuff[2] = 0xff; //表示间隔符，在SWITCH语句中做识别用
    tmdatbuff[3] = tm->tm_min / 10;
    tmdatbuff[4] = tm->tm_min % 10;
    tmdatbuff[5] = 0xff;
    tmdatbuff[6] = tm->tm_sec / 10;
    tmdatbuff[7] = tm->tm_sec % 10;
    for(uint8_t ii=0; ii<8; ii++)
    {
        switch(tmdatbuff[ii])
        {
            
            case 0: //根据变量值（0-9）赋显示的值
                disDat[BASEADD+ii] = DIS_LED_0;
                break;
            case 1:
                disDat[BASEADD+ii] = DIS_LED_1;
                break;
            case 2:
                disDat[BASEADD+ii] = DIS_LED_2;
                break;
            case 3:
                disDat[BASEADD+ii] = DIS_LED_3;
                break;
            case 4:
                disDat[BASEADD+ii] = DIS_LED_4;
                break;
            case 5:
                disDat[BASEADD+ii] = DIS_LED_5;
                break;
            case 6:
                disDat[BASEADD+ii] = DIS_LED_6;
                break;
            case 7:
                disDat[BASEADD+ii] = DIS_LED_7;
                break;
            case 8:
                disDat[BASEADD+ii] = DIS_LED_8;
                break;
            case 9:
                disDat[BASEADD+ii] = DIS_LED_9;
                break;
            case 0xff:
                disDat[BASEADD+ii] = DIS_LED_LINE;
                break;
            default:
                break;
        }

    }
    uint8_t checksum = 0;
    for(uint8_t ii=0; ii<(disDatSize-1); ii++)
    {//计算除校验位以外的数据进行异或
        checksum ^= *(disDat+ii);
    }
    checksum ^= 0x02; //模拟码牌机发送数据到键盘，固定与0x02异或
    *(disDat+(disDatSize-1)) = checksum;

    MSG* KeyledMSG = malloc(sizeof(MSG) + sizeof(uint8_t) * disDatSize);
    if(KeyledMSG == NULL)
    {
        PrintMesgStr("[ERROR] 键盘显示屏发送数据时申请内存失败\n");
        WriteMessage2Errorlog("[ERROR] 键盘显示屏发送数据时申请内存失败\n");
        return;
    }
    KeyledMSG->fd = ttyUSBFD;
    KeyledMSG->len = disDatSize;
    memcpy(KeyledMSG->buff, disDat, disDatSize);
    TransferKeyBoardledDat(KeyledMSG);
    free(KeyledMSG);
}


/*
向键盘LED屏发送boot....启动欢迎信息
*/
void DisplayLEDWelcom()
{
    #define BASEADD 31 //A为键盘LED屏显示的起始位置
    #define disDatSize 54
    uint8_t disDat[disDatSize] = {0x02, 0x00, 0x31, 0x01, 0x1C, 0x8F, 0x2D, 0x29, 0x01, 0xC0, 
                        0x27, 0x01, 0x01, 0x2A, 0x01, 0x64, 0x29, 0x01, 0x40, 0x27, 
                        0x01, 0x01, 0x2A, 0x01, 0x64, 0x29, 0x0D, 0xC0, 0x00, 0x00, 
                        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 
                        0x27, 0x01, 0x01, 0x2A, 0x01, 0x64, 0x29, 0x01, 0x97, 0x2A, 
                        0x01, 0x64, 0x03, 0x71 }; //默认全0显示  LED显示位置自数组31个字节处开始，偏移7个字节，共8个字节
    disDat[3] = GetKeyOrder(); //生成一个数据帧序
    disDat[BASEADD+0] = DIS_LED_b;
    disDat[BASEADD+1] = DIS_LED_o;
    disDat[BASEADD+2] = DIS_LED_o;
    disDat[BASEADD+3] = DIS_LED_t;
    disDat[BASEADD+4] = DIS_LED_pot;
    disDat[BASEADD+5] = DIS_LED_pot;
    disDat[BASEADD+6] = DIS_LED_pot;
    disDat[BASEADD+7] = 0; //最后一位不显示
    uint8_t checksum = 0;
    for(uint8_t ii=0; ii<(disDatSize-1); ii++)
    {//计算除校验位以外的数据进行异或
        checksum ^= *(disDat+ii);
    }
    checksum ^= 0x02; //模拟码牌机发送数据到键盘，固定与0x02异或
    *(disDat+(disDatSize-1)) = checksum;
    
    MSG* KeyledMSG = malloc(sizeof(MSG) + sizeof(uint8_t) * disDatSize);
    if(KeyledMSG == NULL)
    {
        PrintMesgStr("[ERROR] 键盘显示屏发送数据时申请内存失败\n");
        WriteMessage2Errorlog("[ERROR] 键盘显示屏发送数据时申请内存失败\n");
        return;
    }
    KeyledMSG->fd = ttyUSBFD;
    KeyledMSG->len = disDatSize;
    memcpy(KeyledMSG->buff, disDat, disDatSize);
    TransferKeyBoardledDat(KeyledMSG);
    free(KeyledMSG);
}


/*
    键盘LED测试字符
    范围0~255
*/
void DisplayLEDTest()
{
    static uint8_t dat = 0;
    #define BASEADD 31 //A为键盘LED屏显示的起始位置
    #define disDatSize 54
    uint8_t disDat[disDatSize] = {0x02, 0x00, 0x31, 0x01, 0x1C, 0x8F, 0x2D, 0x29, 0x01, 0xC0, 
                        0x27, 0x01, 0x01, 0x2A, 0x01, 0x64, 0x29, 0x01, 0x40, 0x27, 
                        0x01, 0x01, 0x2A, 0x01, 0x64, 0x29, 0x0D, 0xC0, 0x00, 0x00, 
                        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 
                        0x27, 0x01, 0x01, 0x2A, 0x01, 0x64, 0x29, 0x01, 0x97, 0x2A, 
                        0x01, 0x64, 0x03, 0x71 }; //默认全0显示  LED显示位置自数组31个字节处开始，偏移7个字节，共8个字节
    disDat[3] = GetKeyOrder(); //生成一个数据帧序
    uint8_t realBit[3] = {0,0,0};
    realBit[0] = (dat) / 100;
    realBit[1] = (dat % 100) / 10;
    realBit[2] = (dat % 100) % 10;
    for(uint8_t ii=0; ii<3; ii++)
    {
        switch(realBit[ii])
        {
            
            case 0: //根据变量值（0-9）赋显示的值
                disDat[BASEADD+ii] = DIS_LED_0;
                break;
            case 1:
                disDat[BASEADD+ii] = DIS_LED_1;
                break;
            case 2:
                disDat[BASEADD+ii] = DIS_LED_2;
                break;
            case 3:
                disDat[BASEADD+ii] = DIS_LED_3;
                break;
            case 4:
                disDat[BASEADD+ii] = DIS_LED_4;
                break;
            case 5:
                disDat[BASEADD+ii] = DIS_LED_5;
                break;
            case 6:
                disDat[BASEADD+ii] = DIS_LED_6;
                break;
            case 7:
                disDat[BASEADD+ii] = DIS_LED_7;
                break;
            case 8:
                disDat[BASEADD+ii] = DIS_LED_8;
                break;
            case 9:
                disDat[BASEADD+ii] = DIS_LED_9;
                break;
            case 0xff:
                disDat[BASEADD+ii] = DIS_LED_LINE;
                break;
            default:
                break;
        }

    }
    disDat[34] = 0;   //  显示格式 255 X
    disDat[35] = dat;
    disDat[36] = dat;
    disDat[37] = dat;
    dat++;
    uint8_t checksum = 0;
    for(uint8_t ii=0; ii<(disDatSize-1); ii++)
    {//计算除校验位以外的数据进行异或
        checksum ^= *(disDat+ii);
    }
    checksum ^= 0x02; //模拟码牌机发送数据到键盘，固定与0x02异或
    *(disDat+(disDatSize-1)) = checksum;
    
    MSG* KeyledMSG = malloc(sizeof(MSG) + sizeof(uint8_t) * disDatSize);
    if(KeyledMSG == NULL)
    {
        PrintMesgStr("[ERROR] 键盘显示屏发送数据时申请内存失败\n");
        WriteMessage2Errorlog("[ERROR] 键盘显示屏发送数据时申请内存失败\n");
        return;
    }
    KeyledMSG->fd = ttyUSBFD;
    KeyledMSG->len = disDatSize;
    memcpy(KeyledMSG->buff, disDat, disDatSize);
    TransferKeyBoardledDat(KeyledMSG);
    free(KeyledMSG);

    sleep(1);
}


/*
向键盘LED屏发送error信息带dat变量的10进制显示
格式 E031  31对应16进制为0X1F， 对应的二进制数为 11111， 每位线程存活，状态置1，否则该位置0
需要转255转为二进制数，以排除是哪个线程故障
*/
void DisplayLEDerror(const uint8_t dat)
{
    #define BASEADD 31 //A为键盘LED屏显示的起始位置
    #define disDatSize 54
    uint8_t disDat[disDatSize] = {0x02, 0x00, 0x31, 0x01, 0x1C, 0x8F, 0x2D, 0x29, 0x01, 0xC0, 
                        0x27, 0x01, 0x01, 0x2A, 0x01, 0x64, 0x29, 0x01, 0x40, 0x27, 
                        0x01, 0x01, 0x2A, 0x01, 0x64, 0x29, 0x0D, 0xC0, 0x00, 0x00, 
                        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 
                        0x27, 0x01, 0x01, 0x2A, 0x01, 0x64, 0x29, 0x01, 0x97, 0x2A, 
                        0x01, 0x64, 0x03, 0x71 }; //默认全0显示  LED显示位置自数组31个字节处开始，偏移7个字节，共8个字节
    disDat[3] = GetKeyOrder(); //生成一个数据帧序
    disDat[BASEADD+0] = DIS_LED_E;
    uint8_t realBit[3] = {0,0,0};
    realBit[0] = (dat) / 100;
    realBit[1] = (dat % 100) / 10;
    realBit[2] = (dat % 100) % 10;
    for(uint8_t ii=0; ii<3; ii++)
    {
        switch(realBit[ii])
        {
            
            case 0: //根据变量值（0-9）赋显示的值
                disDat[BASEADD+1+ii] = DIS_LED_0;
                break;
            case 1:
                disDat[BASEADD+1+ii] = DIS_LED_1;
                break;
            case 2:
                disDat[BASEADD+1+ii] = DIS_LED_2;
                break;
            case 3:
                disDat[BASEADD+1+ii] = DIS_LED_3;
                break;
            case 4:
                disDat[BASEADD+1+ii] = DIS_LED_4;
                break;
            case 5:
                disDat[BASEADD+1+ii] = DIS_LED_5;
                break;
            case 6:
                disDat[BASEADD+1+ii] = DIS_LED_6;
                break;
            case 7:
                disDat[BASEADD+1+ii] = DIS_LED_7;
                break;
            case 8:
                disDat[BASEADD+1+ii] = DIS_LED_8;
                break;
            case 9:
                disDat[BASEADD+1+ii] = DIS_LED_9;
                break;
            case 0xff:
                disDat[BASEADD+1+ii] = DIS_LED_LINE;
                break;
            default:
                break;
        }
    }
    uint8_t checksum = 0;
    for(uint8_t ii=0; ii<(disDatSize-1); ii++)
    {//计算除校验位以外的数据进行异或
        checksum ^= *(disDat+ii);
    }
    checksum ^= 0x02; //模拟码牌机发送数据到键盘，固定与0x02异或
    *(disDat+(disDatSize-1)) = checksum;
    
    MSG* KeyledMSG = malloc(sizeof(MSG) + sizeof(uint8_t) * disDatSize);
    if(KeyledMSG == NULL)
    {
        PrintMesgStr("[ERROR] 键盘显示屏发送数据时申请内存失败\n");
        WriteMessage2Errorlog("[ERROR] 键盘显示屏发送数据时申请内存失败\n");
        return;
    }
    KeyledMSG->fd = ttyUSBFD;
    KeyledMSG->len = disDatSize;
    memcpy(KeyledMSG->buff, disDat, disDatSize);
    TransferKeyBoardledDat(KeyledMSG);
    free(KeyledMSG);
}

/*
向键盘LED屏发送--------,表示码牌机与linux主机无通讯了
需要重新激活码牌机
*/
void DisplayLEDLine()
{
    #define BASEADD 31 //A为键盘LED屏显示的起始位置
    #define disDatSize 54
    uint8_t disDat[disDatSize] = {0x02, 0x00, 0x31, 0x01, 0x1C, 0x8F, 0x2D, 0x29, 0x01, 0xC0, 
                        0x27, 0x01, 0x01, 0x2A, 0x01, 0x64, 0x29, 0x01, 0x40, 0x27, 
                        0x01, 0x01, 0x2A, 0x01, 0x64, 0x29, 0x0D, 0xC0, 0x00, 0x00, 
                        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 
                        0x27, 0x01, 0x01, 0x2A, 0x01, 0x64, 0x29, 0x01, 0x97, 0x2A, 
                        0x01, 0x64, 0x03, 0x71 }; //默认全0显示  LED显示位置自数组31个字节处开始，偏移7个字节，共8个字节
    disDat[3] = GetKeyOrder(); //生成一个数据帧序
    for(uint8_t ii=0; ii<8; ii++)
    {
        disDat[BASEADD+ii] = DIS_LED_LINE;
    }
    uint8_t checksum = 0;
    for(uint8_t ii=0; ii<(disDatSize-1); ii++)
    {//计算除校验位以外的数据进行异或
        checksum ^= *(disDat+ii);
    }
    checksum ^= 0x02; //模拟码牌机发送数据到键盘，固定与0x02异或
    *(disDat+(disDatSize-1)) = checksum;
    
    MSG* KeyledMSG = malloc(sizeof(MSG) + sizeof(uint8_t) * disDatSize);
    if(KeyledMSG == NULL)
    {
        PrintMesgStr("[ERROR] 键盘显示屏发送数据时申请内存失败\n");
        WriteMessage2Errorlog("[ERROR] 键盘显示屏发送数据时申请内存失败\n");
        return;
    }
    KeyledMSG->fd = ttyUSBFD;
    KeyledMSG->len = disDatSize;
    memcpy(KeyledMSG->buff, disDat, disDatSize);
    TransferKeyBoardledDat(KeyledMSG);
    free(KeyledMSG);
}



/*
键盘LED屏显示正在传输的信息
*/
void DisplayLEDTrasfer()
{
    #define BASEADD 31 //A为键盘LED屏显示的起始位置
    #define disDatSize 54
    uint8_t disDat[disDatSize] = {0x02, 0x00, 0x31, 0x01, 0x1C, 0x8F, 0x2D, 0x29, 0x01, 0xC0,  //9
                        0x27, 0x01, 0x01, 0x2A, 0x01, 0x64, 0x29, 0x01, 0x40, 0x27,  // 19
                        0x01, 0x01, 0x2A, 0x01, 0x64, 0x29, 0x0D, 0xC0, 0x00, 0x00, 
                        0x00, 0x00, 0x80, 0x80, 0x80, 0x80, 0x00, 0x00, 0x00, 0x00, 
                        0x27, 0x01, 0x01, 0x2A, 0x01, 0x64, 0x29, 0x01, 0x97, 0x2A, 
                        0x01, 0x64, 0x03, 0x71 }; //默认全0显示  LED显示位置自数组31个字节处开始，偏移7个字节，共8个字节
    disDat[3] = GetKeyOrder(); //生成一个数据帧序
    disDat[BASEADD+0] = DIS_LED_LINE;
    disDat[BASEADD+1] = 0x00;
    disDat[BASEADD+2] = DIS_LED_P;
    disDat[BASEADD+3] = DIS_LED_E;
    disDat[BASEADD+4] = DIS_LED_N;
    disDat[BASEADD+5] = DIS_LED_d;
    disDat[BASEADD+6] = 0x00;
    disDat[BASEADD+7] = DIS_LED_LINE; 
    uint8_t checksum = 0;
    for(uint8_t ii=0; ii<(disDatSize-1); ii++)
    {//计算除校验位以外的数据进行异或
        checksum ^= *(disDat+ii);
    }
    checksum ^= 0x02; //模拟码牌机发送数据到键盘，固定与0x02异或
    *(disDat+(disDatSize-1)) = checksum;
    
    MSG* KeyledMSG = malloc(sizeof(MSG) + sizeof(uint8_t) * disDatSize);
    if(KeyledMSG == NULL)
    {
        PrintMesgStr("[ERROR] 键盘显示屏发送数据时申请内存失败\n");
        WriteMessage2Errorlog("[ERROR] 键盘显示屏发送数据时申请内存失败\n");
        return;
    }
    KeyledMSG->fd = ttyUSBFD;
    KeyledMSG->len = disDatSize;
    memcpy(KeyledMSG->buff, disDat, disDatSize);
    TransferKeyBoardledDat(KeyledMSG);
    free(KeyledMSG);
}

/*
功能：将小票中流水号由16位变成15位，15位就不改变
*/
void format_string(char *str) 
{
    char prefix[20]; // 存放前面的固定部分 (0013260326)
    int suffix_num;  // 存放后面的数字值
    if(strlen(str) == 15) return; //15位数据不做处理
    // 1. 解析字符串
    // %10s 读取前10个字符作为前缀
    // %d 自动读取后面的整数并忽略前导零
    if (sscanf(str, "%10s%d", prefix, &suffix_num) != 2) {
        printf("解析失败\n");
        return;
    }

    // 2. 重新格式化
    // %s 输出前缀
    // %05d 输出整数，强制宽度为5，不足补0
    sprintf(str, "%s%05d", prefix, suffix_num);
}
