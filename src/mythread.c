#include "mythread.h"
#include "myproc.h"
#include "main.h"
#include "myiconv.h"

pthread_t socketThreadID; //此线程负责处理网络接口过来的收银机小票数据
pthread_t ttyS0RxThreadID; //此线程负责处理接码牌机过来数据
pthread_t ttyS1RxThreadID; //此线程负责处理收银机串口发送过来的小票数据
pthread_t ttyUSBRxThreadID; //此线程负责处理码牌机键盘发送过来的数据
pthread_t USBHIDRxThreadID; //此线程负责处理模拟码牌机键盘发送到码牌机的数据
pthread_t fileModifyThreadID; //此线程负责检查yan.dat tel.dat文件是否有修改，如有改动，重新读取文件数据
pthread_t threadID[THREADMAXNUM] = {0,0,0,0,0}; //保存创建线程的ID，在主程序中定时检查线程是否存活，缺少一个线程，主程序停止运行
struct _MAPAISTATUS mapaiStatus = {
    .count_1A = 0,
    .count_1C = 0,
    .workOK = 0
};



/*
    功能：更新码机当前状态
    datType：传入解析后数据类型，1A/1C/16，
            对数据类型计数，1A类型1次， 1C类型5次，认为与码牌机互联通讯成功，置位mapaiStatus.workOK.
    返回值：返回pStatus.workOK的值
*/
uint8_t UpdateMapaiStatus(const uint8_t datType,  struct _MAPAISTATUS* pStatus)
{
    pthread_mutex_lock(&mtxMapaiStatus);
    if(datType == 0x1A)
    {
        (pStatus->count_1A) = 1;
        pStatus->workOK = 0;
        pStatus->count_1C = 0;
    }
    if((datType == 0x1C) && ((pStatus->count_1A) == 1))
    {
        (pStatus->count_1C)++;
    }
    if(((pStatus->count_1A) == 1) && ((pStatus->count_1C) >= 2))
    {
        pStatus->workOK = 1;
    }
    pthread_mutex_unlock(&mtxMapaiStatus);
    // PrintMesgStr("[DEBUG] 1A: %d,\t1C: %d\tWorkStatus: %d\n", pStatus->count_1A, pStatus->count_1C, pStatus->workOK);
    return pStatus->workOK;
}

//获取码牌机是否在线状态
uint16_t GetMapaiStatus()
{
    uint16_t status = 0;
    pthread_mutex_lock(&mtxMapaiStatus);
    status = mapaiStatus.workOK;
    pthread_mutex_unlock(&mtxMapaiStatus);
    return status;
}

/*
    功能：等待码牌机与主机连接就绪，因码牌机会不定时发送DEVINFO/RESET信号，在处理完RESET信号前，处于一个等待状态
    主要是判断mapaiStatus.workOK是否置位
*/
void WaitMapaiReady()
{
    uint16_t status = 0;
    uint16_t loop = 20; //超时设置为2秒
    pthread_mutex_lock(&mtxMapaiStatus);
    status = mapaiStatus.workOK;
    pthread_mutex_unlock(&mtxMapaiStatus);
    if(status ==0) PrintMesgStr("[WARNING] 等待码牌机DEVINFO/RESET信号\n"); //初次判断码牌信号是否就绪
        else return;//直接返回
    for(uint16_t ii=0; ii<loop; ii++) //等待码牌信息就绪
    {
        pthread_mutex_lock(&mtxMapaiStatus);
        status = mapaiStatus.workOK;
        pthread_mutex_unlock(&mtxMapaiStatus);
        if(status ==0) 
        {
            usleep(100000); //延时100ms检查一次          
        }
        else 
         {
            PrintMesgStr("[SUCCESS] 码牌机DEVINFO/RESET信号准备就绪\n");
            return; //结束循环返回
         }
        
    }
    PrintMesgStr("[ERROR] 等待超时，请检查码牌机工作状态\n");//超时退出 
    WriteMessage2Errorlog("等待超时，请检查码牌机工作状态\n");
}

/*
//子线程，接码牌机过来数据
*/
void* TTYS0RxThreadProcess(void *msg) 
{
    prctl(PR_SET_NAME, (unsigned long)"Tick", 0, 0, 0);
    threadID[2] = pthread_self();
    MSG *pmsg = msg;
    if((pmsg->fd) <0)
    {
        PrintMesgStr("[ERROR] 操作描述符fd无效，(TTYS0RxThreadProcess)线程退出\n");
        WriteMessage2Errorlog("操作描述符fd无效，(TTYS0RxThreadProcess)线程退出\n");
        return 0;
    }
    uint8_t ttyBitDat = 0;
    uint16_t ttyDatCount = 0;
    uint8_t stepStatus = 0;
    int8_t readFlag = 0;
    uint16_t maxDatLen = 6; //记录不同命令模式下数据的长度，默认最小长度，6个字节
    while(1)
    {
    
       if(ttyDatCount >=TTYS0RXBUFFSIZE) 
        {
            stepStatus = 0; //超出缓冲区
            PrintMesgStr("[ERROR] 缓冲区(TTYS0RXBUFFSIZE)溢出\n");
            WriteMessage2Errorlog("缓冲区(TTYS0RXBUFFSIZE)溢出\n");
           // break;
        }
       switch (stepStatus) //状态机
       {
            case 0x00: //初始化变量
                memset(pttyS0RxBuff, 0, TTYS0RXBUFFSIZE);
                ttyDatCount = 0;
                maxDatLen = 0;
                stepStatus = 1;               
                break;

            case 0x01: //接收到0x02,表示数据开始
                readFlag = read(pmsg->fd, &ttyBitDat, 1);
                if (readFlag <0) 
                {//接收数据出错，read函数返回错误，直接重置，重新等待数据开始
                    stepStatus = 0;
                    break;
                }
                if(ttyBitDat == 0x02) 
                {
                    stepStatus = 2; 
                    *(pttyS0RxBuff+ttyDatCount) = ttyBitDat;
                    ttyDatCount++;
                }
                break;
            
            case 0x02: //接收总长数据
                readFlag = read(pmsg->fd, &ttyBitDat, 1);
                if (readFlag <0) 
                {
                    stepStatus = 0;
                    break;
                }
                *(pttyS0RxBuff+ttyDatCount) = ttyBitDat;
                ttyDatCount++;
                if(ttyDatCount >3)
                {
                    maxDatLen = (uint16_t)*(pttyS0RxBuff+1);
                    maxDatLen <<= 8;
                    maxDatLen |= (uint16_t)*(pttyS0RxBuff+2);
                    stepStatus = 0x03;
                }
                break;

            case 0x03://按数据包中接收到指定长度的数据后，进入下一步接收校验位
                readFlag = read(pmsg->fd, &ttyBitDat, 1);
                if (readFlag <0) 
                {
                    stepStatus = 0;
                    break;
                }
                *(pttyS0RxBuff+ttyDatCount) = ttyBitDat;
                ttyDatCount++;
                if(ttyDatCount > maxDatLen+0x03)  stepStatus = 0x04; // +3 补齐数据字节总长度(开始符1字节+数据长度2字节
                break;

            case 0x04: //接收校验位
                readFlag = read(pmsg->fd, &ttyBitDat, 1);
                if (readFlag <0) 
                {
                    stepStatus = 0;
                    break;
                }
                *(pttyS0RxBuff+ttyDatCount) = ttyBitDat;
                stepStatus = 0x05;
                break;

            case 0x05: //对数据进行校验，解析数据
                uint8_t checksum = 0;
                for(uint16_t ii=0; ii<ttyDatCount; ii++)
                { //计算除校验位以外的数据进行异或
                    checksum ^= *(pttyS0RxBuff+ii);
                }
                checksum ^= 0x02; //码牌端发过来的数据

                if(checksum == *(pttyS0RxBuff+ttyDatCount)) 
                {
                    //数据校验正确
                    stepStatus = 0x00;
                    pmsg->len = ttyDatCount+1;
                    // CP pttyS0RxBuff的数据到 pmsg->buff
                    memcpy(pmsg->buff, pttyS0RxBuff, pmsg->len);
                    // for(uint16_t ii=0; ii<pmsg->len; ii++)
                    // {
                    //     // pmsg->buff[ii] = *(pttyS0RxBuff+ttyDatCount);
                    //     pmsg->buff[ii] = *(pttyS0RxBuff+ii);
                    // }
                    AnalysisMAPAICommand(pmsg->buff);
                   //打印接收到的数据
                    //数据输出
                    if(mapaiCommand.mode == 0x1a)
                    {
                        PrintDebugMesgStr("linux <<<<<-- mapai [DATA] DevInfo, len: %d bytes: ",pmsg->len);
                    }
                    if(mapaiCommand.mode == 0x16)
                    {
                        PrintDebugMesgStr("linux <<<<<-- mapai [DATA] Tick, len: %d bytes: ",pmsg->len);
                    }
                    if(mapaiCommand.mode == 0x1c)
                    {
                        PrintDebugMesgStr("linux <<<<<-- mapai [DATA] Reset, len: %d bytes: ",pmsg->len);
                    }
                    for(int kk=0; kk<pmsg->len; kk++)
                    {
                        PrintDebugMesgStr("%02x ", *(pmsg->buff+kk));
                    }
                    PrintDebugMesgStr("\n");

                    alarm(0); //收到主机回复，取消alarm信号
                    pthread_mutex_lock(&mtxValueCount);
                    atomic_store(&alarmTime, 0);; // 对此变量清零
                    pthread_mutex_unlock(&mtxValueCount);
                    switch(mapaiCommand.mode)
                    {
                        case 0x1A: //上电获取版本信息，设备信息等
                            CacelRepeateTrsfer();    
                            UpdateMapaiStatus(mapaiCommand.mode, &mapaiStatus); 
                            pthread_mutex_lock(&mtxCPYdata);     
                            memset(ttyS0_repeatMSG, 0, sizeof(MSG)+ sizeof(uint8_t) * TTYS0RXBUFFSIZE); 
                            pthread_mutex_unlock(&mtxCPYdata);
                            GenerateVersionMsg(ttyS0_verMSG);  
                            usleep(5000);
                            TTYtransferDatWithout(ttyS0_verMSG);
                            break;
                        
                        case 0x1C: //RESET
                            CacelRepeateTrsfer();
                            UpdateMapaiStatus(mapaiCommand.mode, &mapaiStatus);
                            pthread_mutex_lock(&mtxCPYdata);                          
                            memset(ttyS0_repeatMSG, 0, sizeof(MSG)+ sizeof(uint8_t) * TTYS0RXBUFFSIZE); 
                            pthread_mutex_unlock(&mtxCPYdata);
                            GenerateInitMsg(ttyS0_initMSG);   
                            usleep(5000);                         
                            TTYtransferDatWithout(ttyS0_initMSG);                        
                            break;
                        
                        case 0x16: //巡问TICK信号           
                            GeneratePeriodResponseMsg(ttyS0_ackMSG); //生成数据 
                            usleep(5000);                         
                            TTYtransferDat(ttyS0_ackMSG);
                            //复制ttyS0_askMSG结构体，在主程序中，每隔1秒创建一个线程再次回复
                            pthread_mutex_lock(&mtxCPYdata);
                            memcpy(ttyS0_repeatMSG, ttyS0_ackMSG, sizeof(MSG)+ sizeof(uint8_t) * TTYS0RXBUFFSIZE);
                            pthread_mutex_unlock(&mtxCPYdata);
                            alarm(10); //10秒后，无再次巡问，则发送会员号码激活码牌
                            pthread_mutex_lock(&mtxDisStatus);
                            if(atomic_load(&g_funMode) == 2)  //处于显示--------状态时
                            {
                                atomic_store(&g_funMode, 0); //与码牌机恢复连线时，置MODE状态为正常状态
                                pthread_mutex_lock(&mtxValueCount);
                                atomic_store(&isCashMode, 0);//清零收银模式，否则码牌机联机时，键盘LED显示状态不正确
                                pthread_mutex_unlock(&mtxValueCount);
                                PrintMesgStr("[NOTICE] 码牌机在线，当前显示模式：%d\n", atomic_load(&g_funMode));
                            }
                            pthread_mutex_unlock(&mtxDisStatus);
                            break;

                        default:
                            PrintMesgStr("[ERROR] 收到来自码牌机未知的命令模式，数据长度：%d bytes: ", pmsg->len);
                            WriteMessage2Errorlog("收到来自码牌机未知的命令模式\n");
                            for(int kk=0; kk<ttyDatCount+1; kk++)
                            {
                                PrintDebugMesgStr("%02x ", *(pmsg->buff+kk));
                            }
                            PrintDebugMesgStr("\n");
                            break;
                    }
                //处理结束
                }else
                {
                    //数据校验不正确
                     PrintMesgStr("[ERROR] 数据校验错误，来自码牌机数据，已对数据做放弃处理\n");
                     WriteMessage2Errorlog("数据校验错误，来自码牌机数据，已对数据做放弃处理\n");
                     stepStatus = 0x00; //
                }
                break;

            default:
                stepStatus = 0x00;
                break;
       }
    }
    PrintMesgStr("[ERROR] 线程(TTYS0RxThreadProcess)已退出\n");
    WriteMessage2Errorlog("线程(TTYS0RxThreadProcess)已退出\n");
    return msg;
}

/*
//ttyS0发送数据线程
*/
void* TxThreadProcess(void *msg)
{
    pthread_mutex_lock(&mtxDevComm); //加锁
    MSG *pmsg = (MSG*)msg;
    if((pmsg->fd) < 0) 
    {
        PrintMesgStr("[ERROR] 设备描述符无效，线程(TxThreadProcess)退出\n");
        WriteMessage2Errorlog("设备描述符无效，线程(TxThreadProcess)退出\n");
        pthread_exit(NULL);
    }
    uint16_t txStatus = write(pmsg->fd, pmsg->buff, pmsg->len); //发送数据至码牌机
    if(txStatus < 0) 
    {
        PrintMesgStr("[ERROR] ttyS0写数据时，发生错误\n");
        WriteMessage2Errorlog("ttyS0写数据时，发生错误\n");
    }
    //解析结果
    //数据输出
    if(*((pmsg->buff)+0) == 0x06) //回复码牌
    {
        if(*((pmsg->buff)+5) == 0x1A)
        {
            PrintDebugMesgStr("linux -->>>>> mapai [DATA] DevInfo, len: %d bytes: ", txStatus);
        }
        if(*((pmsg->buff)+5) == 0x1c)
        {
            PrintDebugMesgStr("linux -->>>>> mapai [DATA] Reset, len: %d bytes: ", txStatus);
        }
        if(*((pmsg->buff)+5) == 0x16)
        {
            PrintDebugMesgStr("linux -->>>>> mapai [DATA] Tick, len: %d bytes: ", txStatus);
        }
    }
    if(*((pmsg->buff)+0) == 0x02) 
        {
            if(*((pmsg->buff)+4) == 0xA3)
            {
                PrintDebugMesgStr("linux -->>>>> mapai [DATA] Key, len: %d bytes: ", txStatus);
            }
        }
    for(int kk=0; kk<pmsg->len; kk++) //打印整个数据HEX
    {
        PrintDebugMesgStr("%02x ", pmsg->buff[kk]);
    }
    PrintDebugMesgStr("\n");
    //结束 
    pthread_mutex_unlock(&mtxDevComm); 
    pthread_exit(msg);
}


/*
 创建新线程发送
参数msg结构体保存有串口文件设备的FD
根据FD的值，确定使用哪个设备发送文件
*/
void TTYtransferDat(void *msg)
{
    WaitMapaiReady(); 
    pthread_t threadTTYTxID;
    // usleep(10000);
    if( pthread_create(&threadTTYTxID, NULL, TxThreadProcess, msg) !=0 )
    {
        PrintMesgStr("[ERROR] 创建tty发送线程失败\n");
        WriteMessage2Errorlog("创建tty发送线程失败\n");
        return;
    }
    pthread_join(threadTTYTxID, NULL); 
}

/*
功能：数据解析后创建线程发送数据，
特点：不理会mapaistatus.workok标志，直接发送
*/
void TTYtransferDatWithout(void *msg)
{ 
    pthread_t threadTTYTxID;
    // usleep(10000);
    if( pthread_create(&threadTTYTxID, NULL, TxThreadProcess, msg) !=0 )
    {
        PrintMesgStr("[ERROR] 创建tty发送线程失败\n");
        WriteMessage2Errorlog("创建tty发送线程失败\n");
        return;
    } 
    pthread_join(threadTTYTxID, NULL);
}


/*
//子线程，ttyUSB接键盘过来的数据 CH340
说明： 键盘LED回复有两种数据格式，02与06开头的数据
02为键盘主动发送的数据，如有键按下
06为键盘响应数据，如向键盘LED屏写入数据后的回复
*/
void* TTYUSBRxThreadProcess(void *msg) 
{
    prctl(PR_SET_NAME, (unsigned long)"KeyBoard", 0, 0, 0);
    threadID[1] = pthread_self();
    MSG *pmsg = (MSG*)msg;
    if((pmsg->fd) <0)
    {
        PrintMesgStr("[ERROR] 设备描述符无效，线程(TTYUSBRxThreadProcess)已退出\n");
        WriteMessage2Errorlog("设备描述符无效，线程(TTYUSBRxThreadProcess)已退出\n");
        return 0;
    }
    uint8_t ttyBitDat = 0;
    uint16_t ttyDatCount = 0;
    uint8_t stepStatus = 0;
    int8_t readFlag = 0;
    uint16_t maxDatLen = 6; //记录不同命令模式下数据的长度，默认最小长度，6个字节
    uint16_t rxdatlen = 0; //记录接收有效数据时的长度计数

    while(1)
    {
       if(ttyDatCount >=TTYUSBRXBUFFSIZE) 
        {
            stepStatus = 0; //超出缓冲区
            PrintMesgStr("[ERROR] 缓冲区已溢出(ttyUSB keyboard)\n");
            WriteMessage2Errorlog("缓冲区已溢出(ttyUSB keyboard)\n");
           // break;
        }
       switch (stepStatus) //状态机
       {
            case 0x00: //初始化变量
                memset(pttyUSBRxBuff, 0, TTYUSBRXBUFFSIZE);
                ttyDatCount = 0;
                maxDatLen = 0;
                stepStatus = 1;
                rxdatlen = 0;               
                break;

            case 0x01: //接收到0x02,0x06表示数据开始
                readFlag = read(pmsg->fd, &ttyBitDat, 1);
                if (readFlag <0) 
                {//接收数据出错，read函数返回错误，直接重置，重新等待数据开始
                    stepStatus = 0;
                    break;
                } 
                if(ttyBitDat == 0x02) 
                {
                    *(pttyUSBRxBuff+ttyDatCount) = ttyBitDat;
                    ttyDatCount++;
                    stepStatus = 0x03; //02开头的数据，表示主动发送,直接进入接收长度环接
                }
                if(ttyBitDat == 0x06) 
                {
                    *(pttyUSBRxBuff+ttyDatCount) = ttyBitDat;
                    ttyDatCount++;
                    stepStatus = 0x02; //06开头的数据，表示响应,多接一个02
                } 
                break;
            
            case 0x02://此步骤仅06开头的数据才用，02开头的直接跳过
                readFlag = read(pmsg->fd, &ttyBitDat, 1);
                if (readFlag <0) 
                {//接收数据出错，read函数返回错误，直接重置，重新等待数据开始
                    stepStatus = 0;
                    break;
                }
                if(ttyBitDat == 0x02) //06开头，接着是02才下一步，否则数据错误从头开始
                {
                *(pttyUSBRxBuff+ttyDatCount) = ttyBitDat;
                ttyDatCount++;
                stepStatus = 0x03;
                } else stepStatus = 0;
                break;

            case 0x03: //接收总长数据，先接收第一个字节
                readFlag = read(pmsg->fd, &ttyBitDat, 1);
                if (readFlag <0) 
                {
                    stepStatus = 0;
                    break;
                }
                *(pttyUSBRxBuff+ttyDatCount) = ttyBitDat;
                ttyDatCount++;
                stepStatus = 0x04;
                break;
            
            case 0x04: //接收数据总长度，接收第二个字节
                readFlag = read(pmsg->fd, &ttyBitDat, 1);
                if (readFlag <0) 
                {
                    stepStatus = 0;
                    break;
                }
                *(pttyUSBRxBuff+ttyDatCount) = ttyBitDat;
                ttyDatCount++;
                if(*(pttyUSBRxBuff+0) == 0x02)
                {
                    maxDatLen = (uint16_t)*(pttyUSBRxBuff+1);
                    maxDatLen <<= 8;
                    maxDatLen |= (uint16_t)*(pttyUSBRxBuff+2);
                }
                if(*(pttyUSBRxBuff+0) == 0x06)
                {
                    maxDatLen = (uint16_t)*(pttyUSBRxBuff+2);
                    maxDatLen <<= 8;
                    maxDatLen |= (uint16_t)*(pttyUSBRxBuff+3);
                }
                stepStatus = 0x05;
                break;

            case 0x05://按数据包中接收到指定长度的数据
                readFlag = read(pmsg->fd, &ttyBitDat, 1);
                if (readFlag <0) 
                {
                    stepStatus = 0;
                    break;
                }
                *(pttyUSBRxBuff+ttyDatCount) = ttyBitDat;
                if(rxdatlen < maxDatLen-1) 
                 {   //指定数据长度还未接收完
                    ttyDatCount++;
                    rxdatlen++; //表明已接收了多少个有效数据计数
                 } else 
                    {  
                        stepStatus = 0x06; //已接收到指定长度的数据
                        ttyDatCount++; //指针指向下一缓冲位置
                    }
                break;

            case 0x06: //接收停止位 03
                readFlag = read(pmsg->fd, &ttyBitDat, 1);
                if (readFlag <0) 
                {
                    stepStatus = 0;
                    break;
                }
                *(pttyUSBRxBuff+ttyDatCount) = ttyBitDat;
                ttyDatCount++;
                stepStatus = 0x07;
                break;

            case 0x07: //接收校验位
                readFlag = read(pmsg->fd, &ttyBitDat, 1);
                if (readFlag <0) 
                {
                    stepStatus = 0;
                    break;
                }
                *(pttyUSBRxBuff+ttyDatCount) = ttyBitDat;
                ttyDatCount++;
                stepStatus = 0x08;
                break;

            case 0x08: //对数据进行校验，解析数据
                uint8_t checksum = 0;
                for(uint16_t ii=0; ii<ttyDatCount-1; ii++) //除校验位以外的所有数据
                { //计算除校验位以外的数据进行异或
                    checksum ^= *(pttyUSBRxBuff+ii);
                }
                if(*(pttyUSBRxBuff+0) == 0x02) checksum ^= 0x02; //对02开头的数据进行校验码计算
                if(*(pttyUSBRxBuff+0) == 0x06) checksum ^= 0x04;//对06开头的数据进行校验码计算
                if(checksum == *(pttyUSBRxBuff+ttyDatCount-1)) 
                {
                    //数据校验正确
                    pmsg->len = ttyDatCount; //数据总长
                    // CP pttyUSBRxBuff的数据到 pmsg->buff
                    memcpy(pmsg->buff, pttyUSBRxBuff, pmsg->len);
                    // for(uint16_t ii=0; ii<pmsg->len; ii++)
                    // {
                    //     pmsg->buff[ii] = *(pttyUSBRxBuff+ii);

                    // }
                    AnalysisKEYBOARDCommand(pmsg->buff); //解析数据包，包括02与06开头的键盘数据包
                    //测试数据分析结果  
                    PrintDebugMesgStr("linux <<<<<-- KeyBoard [DATA] Key, len: %d bytes: ", pmsg->len);
                    for(int kk=0; kk<pmsg->len; kk++)
                    {
                        // printf("%02x ", *(pmsg->buff+kk));
                        PrintDebugMesgStr("%02x ", *(pmsg->buff+kk));
                    }
                    PrintDebugMesgStr("\n");
                    if(keyCommand.head == 0x02) //如果是02开头的数据包
                    {
                        uint8_t isTrasferModeCopy = 0;
                        pthread_mutex_lock(&mtxValueCount);
                        isTrasferModeCopy = atomic_load(&isTrasferMode); //生成副本
                        pthread_mutex_unlock(&mtxValueCount);
                        if((keyCommand.dat[4] == 0x01) && (isTrasferModeCopy == 0)) //小键盘有键按下
                        {
                            GenerateKeyPressMsg(ttyS0_copy, keyCommand.dat[5]); //keyCommand.dat[5]键值
                            TTYtransferDat(ttyS0_copy);
                        }
                    
                        if((keyCommand.dat[4] == 0x00) && (isTrasferModeCopy == 0)) //按键释放且主机向码牌机数据传输完成时才
                        {
                            GenerateKeyReleaseMsg(ttyS0_copy, keyCommand.dat[5]);
                            TTYtransferDat(ttyS0_copy);
                            if(keyCommand.dat[5] == KEY_MEMBER) //如果是会员键
                            {
                                SetMemberOrderForward();
                                TransferMembers(USBHIDdat_MSG);
                                
                            }
                            if(keyCommand.dat[5] == KEY_WORK) //如果是交班键
                            {
                                SetMemberOrderBack();
                                TransferMembers(USBHIDdat_MSG);
                            }
                            if(keyCommand.dat[5] == KEY_CASH) //如果是现金键
                            {
                                pthread_mutex_lock(&mtxValueCount);
                                atomic_store(&isCashMode, 0); //清零变量，让主程序显示时间
                                pthread_mutex_unlock(&mtxValueCount);
                            }
                            if(keyCommand.dat[5] == KEY_CANCEL) //如果是取消键
                            {
                                pthread_mutex_lock(&mtxValueCount);
                                atomic_store(&isCashMode, 0);//清零变量，让主程序显示时间
                                pthread_mutex_unlock(&mtxValueCount);
                            }
                        }
                    }
                    //添加打印信息
                    stepStatus = 0x00;
                }
                else
                {
                    //数据校验不正确
                     PrintMesgStr("[WARNING] 数据校验错误，来自keyboard\n");
                     stepStatus = 0x00; //
                }
                break;

            default:
                stepStatus = 0x00;
                break;
       }
     //  PrintMesgStr("rx key byte: 0x%02x\n", ttyBitDat);
    }
    PrintMesgStr("[ERROR] 线程(TTYUSBRxThreadProcess)已退出\n");
    WriteMessage2Errorlog("线程(TTYUSBRxThreadProcess)已退出\n");
  return msg;
}

/*
//USB HID发送线程处理函数
*/
void* USBHIDTxThreadProcess(void *msg)
{
    pthread_mutex_lock(&mtxUSBdat);
    MSG *pmsg = (MSG*)msg;
    if((pmsg->fd) < 0) 
    {
        PrintMesgStr("[ERROR] 设备描述符错误，线程(USBHIDTxThreadProcess)已退出\n");
        WriteMessage2Errorlog("设备描述符错误，线程(USBHIDTxThreadProcess)已退出\n");
        pthread_exit(NULL);
    }
    uint16_t txStatus = write(pmsg->fd, pmsg->buff, pmsg->len);
    if(txStatus < 0) 
    {
        PrintMesgStr("[ERROR] USB HID写数据发生错误\n");
        WriteMessage2Errorlog("USB HID写数据发生错误\n");
    }
    //测试数据分析结果
    //数据输出
    PrintDebugMesgStr("linux -->>>>> CH9329 [DATA] USB HID, %d bytes: ", txStatus);
    for(int kk=0; kk<pmsg->len; kk++)
    {
        PrintDebugMesgStr("%02x ", pmsg->buff[kk]);
    }
    PrintDebugMesgStr("\n");
    //结束 
    pthread_mutex_unlock(&mtxUSBdat);
    pthread_exit(msg);
}

//USB创建新线程发送
void USBHIDtransferDat(void *msg)
{
    pthread_t threadUSBHIDTxID;
    CacelRepeateTrsfer(); //取消主函数中重复发送TICK信号
    if( pthread_create(&threadUSBHIDTxID, NULL, USBHIDTxThreadProcess, msg) !=0 )
    {
        PrintMesgStr("[ERROR] 创建USB HID发送线程失败\n");
        WriteMessage2Errorlog("创建USB HID发送线程失败\n");
        return;
    }
    pthread_join(threadUSBHIDTxID, NULL);

}

//子线程，接USB HID模块过来的数据,模拟键盘数据发送到码牌机
void* USBHIDRxThreadProcess(void *msg) 
{
    prctl(PR_SET_NAME, (unsigned long)"USBhid", 0, 0, 0);
    threadID[0] = pthread_self();
    MSG *pmsg = (MSG*)msg;
    if((pmsg->fd) <0)
    {
        PrintMesgStr("[ERROR] USBHID设备描述符错误，线程(USBHIDRxThreadProcess)已退出\n");
        WriteMessage2Errorlog("USBHID设备描述符错误，线程(USBHIDRxThreadProcess)已退出\n");
        return 0;
    }
    uint8_t ttyBitDat = 0;
    uint16_t ttyDatCount = 0;
    uint8_t stepStatus = 0;
    int8_t readFlag = 0;
    uint8_t maxDatLen = 0; //记录不同命令模式下数据的长度，默认最小长度，0个字节
    
    while(1)
    {
       if(ttyDatCount >=USBHIDBUFFSIZE) 
        {
            stepStatus = 0; //超出缓冲区
            PrintMesgStr("[ERROR] 缓冲区已溢出(USBHIDBUFFSIZE)\n");
            WriteMessage2Errorlog("缓冲区已溢出(USBHIDBUFFSIZE)\n");
           // break;
        }
       switch (stepStatus) //状态机
       {
            case 0: //初始化变量
                memset(pttyUSBHIDRxBuff, 0, USBHIDBUFFSIZE);
                ttyDatCount = 0;
                maxDatLen = 0;
                stepStatus = 1;  
                atomic_store(&usbhidDataValidFlag, 0);          
                break;

            case 1: //接收到0x57,表示数据HEAD1
                readFlag = read(pmsg->fd, &ttyBitDat, 1);
                if (readFlag <0) 
                {//接收数据出错，read函数返回错误，直接重置，重新等待数据开始
                    stepStatus = 0;
                    break;
                }
                if(ttyBitDat == 0x57)   
                {
                    stepStatus = 2; 
                    *(pttyUSBHIDRxBuff+ttyDatCount) = ttyBitDat;
                    ttyDatCount++;
                }
                break;
            
            case 2://接收到0xAB,表示数据开始
                readFlag = read(pmsg->fd, &ttyBitDat, 1);
                if (readFlag <0) 
                {//接收数据出错，read函数返回错误，直接重置，重新等待数据开始
                    stepStatus = 0;
                    break;
                }
                if(ttyBitDat == 0xAB) 
                {
                    stepStatus = 3; 
                    *(pttyUSBHIDRxBuff+ttyDatCount) = ttyBitDat;
                    ttyDatCount++;
                }

            case 3: //接收地址码
                readFlag = read(pmsg->fd, &ttyBitDat, 1);
                if (readFlag <0) 
                {//接收数据出错，read函数返回错误，直接重置，重新等待数据开始
                    stepStatus = 0;
                    break;
                }           
                stepStatus = 4; 
                *(pttyUSBHIDRxBuff+ttyDatCount) = ttyBitDat;
                ttyDatCount++;
                break;

            case 4: //接收命令码
                readFlag = read(pmsg->fd, &ttyBitDat, 1);
                if (readFlag <0) 
                {//接收数据出错，read函数返回错误，直接重置，重新等待数据开始
                    stepStatus = 0;
                    break;
                }           
                stepStatus = 5; 
                *(pttyUSBHIDRxBuff+ttyDatCount) = ttyBitDat;
                ttyDatCount++;
                break;
            
            case 5: //接收总长数据
                readFlag = read(pmsg->fd, &ttyBitDat, 1);
                if (readFlag <0) 
                {
                    stepStatus = 0;
                    break;
                }
                *(pttyUSBHIDRxBuff+ttyDatCount) = ttyBitDat;
                maxDatLen = ttyBitDat;
                ttyDatCount++;
                if(maxDatLen == 0) stepStatus = 7; //长度为0，直接接收校验位
                else  stepStatus = 6;
                break;

            case 6://按数据包中接收到指定长度的数据后，进入下一步接收校验位
                readFlag = read(pmsg->fd, &ttyBitDat, 1);
                if (readFlag <0) 
                {
                    stepStatus = 0;
                    break;
                }
                *(pttyUSBHIDRxBuff+ttyDatCount) = ttyBitDat;
                ttyDatCount++;
                if(ttyDatCount > maxDatLen+4)  stepStatus = 7; // +4 补齐数据字节总长度(HEAD 2字节 + 地址码 + 命令码 + 长度，共4个字节）
                break;

            case 7: //接收校验位
                readFlag = read(pmsg->fd, &ttyBitDat, 1);
                if (readFlag <0) 
                {
                    stepStatus = 0;
                    break;
                }
                *(pttyUSBHIDRxBuff+ttyDatCount) = ttyBitDat;
                ttyDatCount++;
                stepStatus = 8;
                break;

            case 8: //对数据进行校验，解析数据
                uint8_t checksum = 0;
                for(uint16_t ii=0; ii<ttyDatCount-1; ii++) // -1的目的，除去本身的检验位
                { //计算除校验位以外的数据进行累加和
                    checksum += *(pttyUSBHIDRxBuff+ii);
                    
                }
                if(checksum == *(pttyUSBHIDRxBuff+ttyDatCount)) 
                {
                    //数据校验正确
                    stepStatus = 0; //置位，重新接收新数据 
                    pmsg->len = ttyDatCount;  //长度含了校验位
                    atomic_store(&usbhidDataValidFlag, 1);  
                    // CP pttyUSBHIDRxBuff的数据到 pmsg->buff
                    memcpy(pmsg->buff, pttyUSBHIDRxBuff, pmsg->len);
                    
                    for(uint16_t ii=0; ii<=pmsg->len; ii++)
                    { 
                        PrintDebugMesgStr("%02x ", *( pmsg->buff+ii));
                    }
                    PrintDebugMesgStr("\n");


                    
                }else
                {
                    //数据校验不正确
                     PrintMesgStr("[WARNING] 数据校验错误，来自USB HID模块\n");
                     stepStatus = 0x00; //
                }
                break;

            default:
                stepStatus = 0x00;
                break;
       }
    }
    PrintMesgStr("[ERROR] 线程(USBHIDRxThreadProcess)已退出\n");
    WriteMessage2Errorlog("线程(USBHIDRxThreadProcess)已退出\n");
  return msg;
}

void PrintMesgStr(const char *format, ...)
{
    // 1. 获取高精度时间（微秒级）
    struct timeval tv;
    gettimeofday(&tv, NULL);

    // 2. 转换为本地时间结构
    struct tm tm_info;
    localtime_r(&tv.tv_sec, &tm_info);  // 线程安全版本（Linux）

    // 3. 格式化时分秒部分
    char time_str[64];
    strftime(time_str, sizeof(time_str), "[%H:%M:%S", &tm_info);

    // 4. 拼接毫秒（tv.tv_usec 是微秒，除以 1000 得到毫秒）
    int milliseconds = tv.tv_usec / 1000;
    char full_time_str[80];
    snprintf(full_time_str, sizeof(full_time_str), "%s.%03d] ", time_str, milliseconds);

    // 5. 输出前缀
    fputs(full_time_str, stdout);

    // 6. 转发可变参数
    va_list args;
    va_start(args, format);
    vprintf(format, args);
    va_end(args);
    fflush(stdout); //强制刷新日志
}

void PrintDebugMesgStr(const char *format, ...)
{
    if(DEBUG)
    {
        // 1. 获取高精度时间（微秒级）
        struct timeval tv;
        gettimeofday(&tv, NULL);

        // 2. 转换为本地时间结构
        struct tm tm_info;
        localtime_r(&tv.tv_sec, &tm_info);  // 线程安全版本（Linux）

        // 3. 格式化时分秒部分
        char time_str[64];
        strftime(time_str, sizeof(time_str), "[%H:%M:%S", &tm_info);

        // 4. 拼接毫秒（tv.tv_usec 是微秒，除以 1000 得到毫秒）
        int milliseconds = tv.tv_usec / 1000;
        char full_time_str[80];
        snprintf(full_time_str, sizeof(full_time_str), "%s.%03d] ", time_str, milliseconds);
        
        // 5. 输出前缀
        if (format[0] == '\n' && format[1] == '\0')
        {
        fputs(full_time_str, stdout);
        }  
        // 6. 转发可变参数
        va_list args;
        va_start(args, format);
        vprintf(format, args);
        va_end(args);
        fflush(stdout); //强制刷新日志
    }
    
}

//检测文件是否有修改的线程
void* FileModifyThreadProcess(void* filePathstr)
{
    prctl(PR_SET_NAME, (unsigned long)"FileWatch", 0, 0, 0);
    threadID[4] = pthread_self();
  #define EVENT_BUF_LEN (1024 * (sizeof(struct inotify_event) + 16))
  char buffer[EVENT_BUF_LEN];
  
//   struct _filePathStr filePathPtr = {.telFilePathStr = telptr,
//                                      .yanFilePathStr = yanptr};
  int inotify_fd = inotify_init();
  if (inotify_fd < 0) 
  {
      PrintMesgStr("[ERROR] yan.csv 文件监视失败，已终止程序\n");
      WriteMessage2Errorlog("yan.csv 文件监视失败，已终止程序\n");
      exit(EXIT_FAILURE);
  }
  
  int yanwd= inotify_add_watch(inotify_fd, filePathStru.yanFilePathStr, IN_MODIFY | IN_ATTRIB | IN_DELETE_SELF);
  if (yanwd < 0) 
  {
      PrintMesgStr("[ERROR] yan.csv 添加入监视失败，已终止程序\n");
      WriteMessage2Errorlog("yan.csv 添加入监视失败，已终止程序\n");
      close(inotify_fd);
      exit(EXIT_FAILURE);
  }
  int telwd = inotify_add_watch(inotify_fd, filePathStru.telFilePathStr, IN_MODIFY | IN_ATTRIB | IN_DELETE_SELF);
  if (telwd < 0) 
  {
      PrintMesgStr("[ERROR] tel.csv 文件监视失败，已终止程序\n");
      WriteMessage2Errorlog("tel.csv 文件监视失败，已终止程序\n");
      close(inotify_fd);
      exit(EXIT_FAILURE);
  }
  PrintMesgStr("[NOTICE] 正在监视文件 %s\n", filePathStru.yanFilePathStr);
  PrintMesgStr("[NOTICE] 正在监视文件 %s\n", filePathStru.telFilePathStr);

  int step = 0;
  ssize_t len = 0;
  while(1) // 读取文件状态，进行相关操作
  {
      switch(step)
      {
          case 0: //检测文件状态
              len = read(inotify_fd, buffer, sizeof(buffer));
              if (len < 0) 
              {
                  if (errno == EINTR) break;; // 被信号中断，重试
                   perror("read");
                  step = 0;
                  break;
              }
              step = 1;
              break;

          case 1:
              // 从 buffer缓冲区，遍列解析所有事件
              for (char *ptr = buffer; ptr < buffer + len;) 
              {
                  struct inotify_event *event = (struct inotify_event *)ptr;
                  //根据事件结构体中 wd 参数的数值，来确认哪个文件有修改
                  if(event->wd == yanwd)  //
                  {
                    PrintMesgStr("[NOTICE] yan.csv 文件已修改\n");
                    sleep(1); //延时一下，等待文件操作全部结束
                    if(yanwd > 0)
                    {
                        inotify_rm_watch(inotify_fd, yanwd);
                        yanwd = 0;
                        yanwd= inotify_add_watch(inotify_fd, filePathStru.yanFilePathStr, IN_MODIFY | IN_ATTRIB | IN_DELETE_SELF);
                        if (yanwd < 0) 
                        {
                            PrintMesgStr("[ERROR] yan.csv 添加入监视失败，已终止程序\n");
                            WriteMessage2Errorlog("yan.csv 添加入监视失败，已终止程序\n");
                            close(inotify_fd);
                        }
                    }
                    /*
                    增加文件操作的处理
                    */
                    free(pyaninfo); //删除之前MALLOC的空间，
                    pyaninfo = NULL;
                    GetYanInfoObject(); //重新打开yan.dat文件，并读取数据
                  }

                  if(event->wd == telwd)
                  {
                    PrintMesgStr("[NOTICE] tel.csv 文件已修改\n");
                    sleep(1); //延时一下，等待文件操作全部结束
                    if(telwd > 0)
                    {
                        inotify_rm_watch(inotify_fd, telwd);
                        telwd = 0;
                        telwd = inotify_add_watch(inotify_fd, filePathStru.telFilePathStr, IN_MODIFY | IN_ATTRIB | IN_DELETE_SELF);
                        if (telwd < 0) 
                        {
                            PrintMesgStr("[ERROR] tel.csv 添加入监视失败，已终止程序\n");
                            WriteMessage2Errorlog("tel.csv 添加入监视失败，已终止程序\n");
                            close(inotify_fd);
                        }
                    }
                    /*
                    增加文件操作的处理
                    */
                   free(ptel); //删除之前MALLOC的空间，
                   ptel = NULL;
                   GetTelInfoObject(); //重新打开tel.dat文件，并读取数据
                  }
                  ptr += sizeof(struct inotify_event) + event->len; //指针位置增加
              }
              step = 0;
              break;

              break;
          default:
              break;
      }
  }
    return NULL;
}

void* SocketThreadProcess(void *msg)  //子线程，网口接收收银机过来的小票数据
{
    prctl(PR_SET_NAME, (unsigned long)"Socket", 0, 0, 0);
    threadID[3] = pthread_self();
    uint16_t buffOffset = 0;
    uint8_t stepStatus = 0;
    uint16_t readlen = 0;
    #define TMPSOCKETBUFFSIZE 64
    uint8_t socketBuff[TMPSOCKETBUFFSIZE];
    MSG *pmsg = (MSG*)msg;
    while(1)
    {
        if(buffOffset >=SOCKETBUFFSIZE)  //传入的是MSG结构体，默认大小 5120 byte
        {
            stepStatus = 0; //超出缓冲区
            PrintMesgStr("[ERROR] 套接字缓冲区溢出，数据来自收银端设备\n");
            WriteMessage2Errorlog("套接字缓冲区溢出，数据来自收银端设备\n");
        // break;
        }
        switch(stepStatus)
        {
            case 0: //初始化变量
                memset(socketBuff, 0, TMPSOCKETBUFFSIZE); //接收read的数据
                memset(pmsg->buff, 0, SOCKETBUFFSIZE); //汇总READ的总数据，因不一定一次就能接收完成
                buffOffset = 0;
                readlen = 0;
                pmsg->fd = accept(serverSocket_fd, (struct sockaddr*)&serverSocket_addr, &socketaddrlen);
                //pmsg->fd保存了与客户端通讯的fd
                if(pmsg->fd < 0) //接受客户端连接错误
                {
                    PrintMesgStr("[ERROR] 套接字接受失败，正在重试\n");
                    WriteMessage2Errorlog("套接字接受失败，正在重试\n");
                    stepStatus = 0; 
                    break;
                }else if(pmsg->fd > 0) 
                {
                    PrintMesgStr("[NOTICE] 客户端网络已连接\n");
                    stepStatus = 1; 
                    break;
                } else if(pmsg->fd == 0) 
                {
                    PrintMesgStr("[ERROR] 客户端网络已断开\n");
                    stepStatus = 0;
                    break;
                }
                break;
            case 1://开始接收数据
                readlen = read(pmsg->fd, socketBuff, TMPSOCKETBUFFSIZE-1);
                // PrintMesgStr("[notice] read function return: %d\n", readlen);
                if (readlen <0) 
                {//接收数据出错，read函数返回错误，直接重置，重新等待数据开始
                    PrintMesgStr("[ERROR] 套接字错误，已关闭当前连接，等待新的接入\n");
                    WriteMessage2Errorlog("套接字错误，已关闭当前连接，等待新的接入\n");
                    close(pmsg->fd);
                    stepStatus = 0;
                    PrintMesgStr("[NOTICE] 套接字读取数据时发生错误\n");
                    break;
                }
                else if(readlen > 0)
                { //接收到有效数据时,并对接收到的所有数据进行连续0X0A的查找，有则认为数据结束
                    memcpy(pmsg->buff+buffOffset, socketBuff, readlen); //复制缓冲区数据到pmsg->buff
                    buffOffset += readlen; //偏移量移至本次数据结尾
                    pmsg->len = buffOffset; //数据总长度
                    for(uint16_t ii=0; ii<buffOffset; ii++)
                    {
                        if(ii >= 2) //收到3个字符以上
                        {
                            if((*(pmsg->buff+ii) == 0x0A) && (*(pmsg->buff+ii-1) == 0x0A) && (*(pmsg->buff+ii-2) == 0x0A)) 
                            { //接收到前三个字符为0x0a 0x0a 0x0a，重置，重新开始接收
                                stepStatus =2;
                                close(pmsg->fd); //关闭客户端连接的SOCKET
                                break;
                            }
                        }
                    }
                }
                else if(readlen == 0)
                { //接收完成时                   
                    stepStatus =0;
                    close(pmsg->fd); //关闭客户端连接的SOCKET
                    break;                                                  
                }    
                break;
                
            case 2: //数据接收结束后处理
                stepStatus = 0;
                // PrintMesgStr("[NOTICE] socket analysis data ....");
                char mysqlWriteFailed = 0; //mysql读写失败的标志，1 = 失败   0=成功
                const char startStr[] = "BEGIN;";
                const char commitStr[] = "COMMIT;";
                const char cancelStr[] = "ROLLBACK;";
                pthread_mutex_lock(&mtxValueCount);
                atomic_store(&isCashMode, 1);
                atomic_store(&isTrasferMode, 1);
                pthread_mutex_unlock(&mtxValueCount);
                if(IsReturnBill(pmsg->buff) == 1) //数据是退货单
                {//退货单处理  
                    // //1、先按条码和金额进行数据库查找，找到匹配的，删除
                    //开始mysql删除事务
                    PrintDebugMesgStr("[NOTICE] 小票类型: [ 退单 ]\n");
                    pBillinfo->totalItem = AnalysisBill(pmsg->buff,pBillinfo); //解析小票中的数据
                    pBillinfo->totalPrice = GetBillTotalPrice(pmsg->buff);//获取小票中总金额的数据
                    PrintMesgStr("[NOTICE] 数据库删除事务开始\n");
                    mysqlWriteFailed = 0; //清零错误标志
                    int ret = 0; //清零返回值
                    if(sqlite3_exec(g_sqlite, startStr, NULL, 0, &g_errMsgPtr) != SQLITE_OK) //事务开始
                    {//事务出错
                        PrintMesgStr("[ERROR] 数据库删除事务出错，代码： %s\n", g_errMsgPtr);
                        mysqlWriteFailed = 1; //置位错误标志
                        WriteMessage2Errorlog("<退单>数据库删除事务出错，本次数据库删除操作结束\n");
                        goto END_IF_DELETE_BLOCK; //跳转
                    }
                    sqlite3_stmt* stmtDelete;
                    const char* deletetStr = "DELETE FROM bill WHERE ean13 = ? AND price BETWEEN ? AND ? AND subtotal BETWEEN ? AND ? order by sn desc limit 1;";
                    ret = sqlite3_prepare_v2(g_sqlite, deletetStr, -1, &stmtDelete, NULL); //准备编译字串                
                    if(ret != SQLITE_OK)
                    {
                        PrintMesgStr("[ERROR] 数据库执行准备出错，代码：%s\n", sqlite3_errmsg(g_sqlite));
                        WriteMessage2Errorlog("<退单>数据库字串准备时出错，取消本次数据库写入操作\n");
                        mysqlWriteFailed = 1;
                        sqlite3_finalize(stmtDelete); //释放SQL对象
                        stmtDelete = NULL;
                        goto END_IF_DELETE_BLOCK; //跳转
                    }
                    else //开始邦定参数编译
                    {
                        for(uint16_t ii=0; ii<pBillinfo->totalItem; ii++) //循环读取小票的所有条目，匹配，数据库删除
                        {   
                            double priceMin = pBillinfo->itemInfo[ii].price - 0.001;
                            double priceMax = pBillinfo->itemInfo[ii].price + 0.001;
                            double subtotalMin = pBillinfo->itemInfo[ii].subTotal - 0.001;
                            double subtotalMax = pBillinfo->itemInfo[ii].subTotal + 0.001;                         
                            int retbind = 0;
                            uint8_t bitBindFlag = 0;
                            retbind = sqlite3_bind_text(stmtDelete, 1, (char*)pBillinfo->itemInfo[ii].ean13Code, -1, SQLITE_STATIC);
                            if(retbind != SQLITE_OK) bitBindFlag = (bitBindFlag | 1) <<  1;
                            retbind = sqlite3_bind_double(stmtDelete, 2, priceMin);
                            if(retbind != SQLITE_OK) bitBindFlag = (bitBindFlag | 1) <<  2;
                            retbind = sqlite3_bind_double(stmtDelete, 3, priceMax);
                            if(retbind != SQLITE_OK) bitBindFlag = (bitBindFlag | 1) <<  3;
                            retbind = sqlite3_bind_double(stmtDelete, 4, subtotalMin);
                            if(retbind != SQLITE_OK) bitBindFlag = (bitBindFlag | 1) <<  4;
                            retbind = sqlite3_bind_double(stmtDelete, 5, subtotalMax);
                            if(retbind != SQLITE_OK) bitBindFlag = (bitBindFlag | 1) <<  5;
                            if(bitBindFlag > 0) 
                            {
                                mysqlWriteFailed = 1; //邦定时有一位报错，则置位,
                                PrintMesgStr("[ERROR] 数据库参数邦定操作时有出错\n");
                                WriteMessage2Errorlog("<退单>数据库参数邦定操作时有出错\n");
                                sqlite3_finalize(stmtDelete); //释放SQL对象
                                goto END_IF_DELETE_BLOCK; //跳转
                            }
                            ret = sqlite3_step(stmtDelete); //执行SQL
                            if(ret != SQLITE_DONE) 
                            {
                                PrintMesgStr("数据库执行删除失败，代码：%s\n", sqlite3_errmsg(g_sqlite));
                                mysqlWriteFailed = 1;
                                WriteMessage2Errorlog("<退单>数据库执行删除出错\n");
                                sqlite3_finalize(stmtDelete); //释放SQL对象
                                goto END_IF_DELETE_BLOCK; //跳转
                            }
                            int16_t effectRows = sqlite3_changes(g_sqlite);
                            if( effectRows > 0) //有匹配数据删除
                            {
                                PrintMesgStr("[SUCCESS] 受影响的行数：%d, %s, %s\n", effectRows, gb2312_to_utf8((char*)pBillinfo->itemInfo[ii].nameStr, name_utf8_buff), pBillinfo->itemInfo[ii].ean13Code);
                                
                            }
                            else
                            {
                                PrintMesgStr("[WARNING] 没有匹配的数据可操作\n");
                            }
                            ret = sqlite3_reset(stmtDelete); //重置
                            if(ret != SQLITE_OK) 
                            {
                                PrintMesgStr("数据库重置失败，代码：%s\n", sqlite3_errmsg(g_sqlite));
                                mysqlWriteFailed = 1;
                                WriteMessage2Errorlog("<退单>数据库重置出错\n");
                                sqlite3_finalize(stmtDelete); //释放SQL对象
                                goto END_IF_DELETE_BLOCK; //跳转
                            }
                                             
                        } //for 循环结束
                    }
                    ret = sqlite3_finalize(stmtDelete); //释放SQL对象
                    stmtDelete = NULL;
                    if(ret != SQLITE_OK) 
                    {
                        PrintMesgStr("[ERROR] 数据库最终操作确定失败，代码： %s\n", sqlite3_errmsg(g_sqlite));
                        mysqlWriteFailed = 1;
                    }
                END_IF_DELETE_BLOCK:; //goto语句跳转到此处
                    if(mysqlWriteFailed) //如果失败标志置位
                    { 
                        sqlite3_exec(g_sqlite, cancelStr, NULL, 0, &g_errMsgPtr);//取消事务
                        PrintMesgStr("[WARNING] 数据库事务操作最终状态 [ 回滚 ]\n");
                                    
                    }
                    else
                    {
                        sqlite3_exec(g_sqlite, commitStr, NULL, 0, &g_errMsgPtr);  //提交事务 
                        PrintMesgStr("[SUCCESS] 数据库事务操作最终状态 [ 提交 ]\n");     
                    }
 
                }  // IF{}结束  
                else
                { //正常销售单处理 
                    //1、解析小票数据，
                    //2、按小票内容进行匹配，写入数据库
                    DisplayLEDClear(); //键盘LED屏清屏
                    CacelRepeateTrsfer();
                    alarm(0); //关闭定时巡问超时 
                    PrintMesgStr("[NOTICE] 小票类型 [ 正常销售 ]\n");
                    memset(pBillinfo, 0, sizeof(BILLINFO)); //更新数据前清空billinfo结构体数据
                    pBillinfo->totalItem = AnalysisBill(pmsg->buff,pBillinfo);
                    pBillinfo->totalPrice = GetBillTotalPrice(pmsg->buff);       
                    //打印小票内容，勿删此代码               
                    PrintMesgStr("[NOTICE] 数据总长度：%d 字节\n", buffOffset);
                    uint16_t machItem =  MatchEAN13CODE(pBillinfo, pyaninfo); //匹配条码，并向码牌机传输数据
                    // DisplayTotalCash(pBillinfo->totalPrice); //（已放到线程尾进行）让键盘显示屏显示小票总金额,
                    // PrintMesgStr("[NOTICE] 向码牌机发送商品信息完成\n");
                    printf("\t%-s\n", "小票简讯");
                    printf("%-s\n", "=========================================================");
                    printf("%-12s\t%-s%-11s\n", "  单号    ", "| ", pBillinfo->billSN);
                    printf("%-12s\t%-s%-11d\n", "  商品总数", "| ", pBillinfo->totalItem);
                    printf("%-12s\t%-s%-8.2f\n","  总价    ", "| ", pBillinfo->totalPrice);
                    printf("%-12s\t%-s%-11d\n", "  匹配数  ", "| ", machItem);
                    printf("%-12s\t%-s%-11d\n", "  数据长度", "| ", pmsg->len);
                    printf("%-s\n", "=========================================================");
                    for(uint16_t ii=0; ii<pBillinfo->totalItem; ii++) //循环打印表头及表单
                    {
                        //循环打印信息
                        printf("%-s%-2d\t%-s%-2d\t%-s%-7.2f\n", "  序号：", pBillinfo->itemInfo[ii].serialNum, "数量：", pBillinfo->itemInfo[ii].quantity, "小计：", pBillinfo->itemInfo[ii].subTotal);
                        printf("%-s%-13s\n", "  条码：", pBillinfo->itemInfo[ii].ean13Code);
                        printf("%-s%-13s\n", "  商品名：", gb2312_to_utf8((char*)pBillinfo->itemInfo[ii].nameStr, name_utf8_buff));
                        printf("%-s%-13s\n", "  规格：", gb2312_to_utf8((char*)pBillinfo->itemInfo[ii].contex, contex_utf8_buff));
                        if((ii+1) == pBillinfo->totalItem) printf("%-s\n", "=========================================================");
                        else printf("%-s\n", "---------------------------------------------------------");
                    }
                    fflush(stdout); //强制刷新日志
                    //开始mysql写入事务
                    PrintMesgStr("[NOTICE] 数据库写入事务开始\n");
                    mysqlWriteFailed = 0; //清零错误标志
                    int ret = 0; //清零返回值
                    if(sqlite3_exec(g_sqlite, startStr, NULL, 0, &g_errMsgPtr) != SQLITE_OK) //事务开始
                    {//事务出错
                        PrintMesgStr("[ERROR] 数据库写入事务开始出错，代码： %s\n", g_errMsgPtr);
                        mysqlWriteFailed = 1; //置位错误标志
                        WriteMessage2Errorlog("<正常销售>数据库开始事务出错，本次数据库写入结束\n");
                        goto END_IF_INSERT_BLOCK; //跳转
                    }
                    PrintMesgStr("[NOTICE] 数据库准备编译指令\n");
                    sqlite3_stmt* stmtInsert = NULL;
                    const char* insertStr = "INSERT INTO bill (rxbyte, id, name, contex, ean13, quantity, price, subtotal, createtime) VALUES (?, ?, ?, ?, ?, ?, ?, ?, datetime('now', 'localtime'));";
                    ret = sqlite3_prepare_v2(g_sqlite, insertStr, -1, &stmtInsert, NULL);  //准备编译字串                
                    if(ret != SQLITE_OK)
                    {
                        PrintMesgStr("[ERROR] 数据库执行准备出错，代码：%s\n", sqlite3_errmsg(g_sqlite));
                        WriteMessage2Errorlog("<正常销售>数据库字符串准备时出错，取消本次数据库写入操作\n");
                        mysqlWriteFailed = 1;
                        sqlite3_finalize(stmtInsert); //释放SQL对象
                        stmtInsert = NULL;
                        goto END_IF_INSERT_BLOCK; //跳转
                    }
                    else //开始邦定参数编译
                    {
                        PrintMesgStr("[NOTICE] 数据库邦定参数\n");
                        for(uint16_t ii=0; ii<pBillinfo->totalItem; ii++)
                        {   //写入SQLITE3数据库
                            
                            int retbind = 0;
                            uint8_t bitBindFlag = 0;
                            retbind = sqlite3_bind_int(stmtInsert, 1, pmsg->len);
                            if(retbind != SQLITE_OK) bitBindFlag = (bitBindFlag | 1) <<  1;
                            retbind = sqlite3_bind_text(stmtInsert, 2, (char*)pBillinfo->billSN, -1, SQLITE_STATIC);
                            if(retbind != SQLITE_OK) bitBindFlag = (bitBindFlag | 1) <<  2;
                            retbind = sqlite3_bind_text(stmtInsert, 3, (char*)gb2312_to_utf8((char*)pBillinfo->itemInfo[ii].nameStr, name_utf8_buff), -1, SQLITE_STATIC);
                            if(retbind != SQLITE_OK) bitBindFlag = (bitBindFlag | 1) <<  3;
                            retbind = sqlite3_bind_text(stmtInsert, 4, (char*)gb2312_to_utf8((char*)pBillinfo->itemInfo[ii].contex, contex_utf8_buff), -1, SQLITE_STATIC);
                            if(retbind != SQLITE_OK) bitBindFlag = (bitBindFlag | 1) <<  4;
                            retbind = sqlite3_bind_text(stmtInsert, 5, (char*)pBillinfo->itemInfo[ii].ean13Code, -1, SQLITE_STATIC);
                            if(retbind != SQLITE_OK) bitBindFlag = (bitBindFlag | 1) <<  5;
                            retbind = sqlite3_bind_int(stmtInsert, 6, pBillinfo->itemInfo[ii].quantity);
                            if(retbind != SQLITE_OK) bitBindFlag = (bitBindFlag | 1) <<  6;
                            retbind = sqlite3_bind_double(stmtInsert, 7, pBillinfo->itemInfo[ii].price);
                            if(retbind != SQLITE_OK) bitBindFlag = (bitBindFlag | 1) <<  7;
                            retbind = sqlite3_bind_double(stmtInsert, 8, pBillinfo->itemInfo[ii].subTotal);
                            if(bitBindFlag > 0) 
                            {
                                mysqlWriteFailed = 1; //邦定时有一位报错，则置位,
                                PrintMesgStr("[ERROR] 数据库参数邦定操作时有出错\n");
                                WriteMessage2Errorlog("<正常销售>数据库参数邦定操作时有出错\n");
                                sqlite3_finalize(stmtInsert); //释放SQL对象
                                goto END_IF_INSERT_BLOCK; //跳转
                            }
                            PrintMesgStr("[NOTICE] 数据库执行编译指令\n");
                            ret = sqlite3_step(stmtInsert); //执行SQL
                            if(ret != SQLITE_DONE) 
                            {
                                PrintMesgStr("数据库执行写入失败，代码：%s\n", sqlite3_errmsg(g_sqlite));
                                mysqlWriteFailed = 1;
                                WriteMessage2Errorlog("<正常销售>数据库执行命令出错\n");
                                sqlite3_finalize(stmtInsert); //释放SQL对象
                                goto END_IF_INSERT_BLOCK; //跳转
                            }
                            PrintMesgStr("[NOTICE] 数据库重置邦定状态\n");
                            ret = sqlite3_reset(stmtInsert); //重置
                            if(ret != SQLITE_OK) 
                            {
                                PrintMesgStr("数据库重置失败，代码：%s\n", sqlite3_errmsg(g_sqlite));
                                mysqlWriteFailed = 1;
                                WriteMessage2Errorlog("<正常销售>数据库重置出错\n");
                                sqlite3_finalize(stmtInsert); //释放SQL对象
                                goto END_IF_INSERT_BLOCK; //跳转
                            }
                                             
                        } //for 循环结束
                    }
                    PrintMesgStr("[NOTICE] 数据库清理内存\n");
                    ret = sqlite3_finalize(stmtInsert); //释放SQL对象
                    stmtInsert = NULL;
                    if(ret != SQLITE_OK) 
                    {
                        PrintMesgStr("[ERROR] 数据库最终确定失败，代码： %s\n", sqlite3_errmsg(g_sqlite));
                        mysqlWriteFailed = 1;
                    }
                END_IF_INSERT_BLOCK:; //goto语句跳转到此处
                    if(mysqlWriteFailed) //如果失败标志置位
                    { 
                        sqlite3_exec(g_sqlite, cancelStr, NULL, 0, &g_errMsgPtr);//取消事务
                        PrintMesgStr("[WARNING] 数据库事务操作最终状态 [ 回滚 ]\n");
                                    
                    }
                    else
                    {
                        sqlite3_exec(g_sqlite, commitStr, NULL, 0, &g_errMsgPtr);  //提交事务 
                        PrintMesgStr("[SUCCESS] 数据库事务操作最终状态 [ 提交 ]\n");     
                    }
 
                } // if else{} 结束
                pthread_mutex_lock(&mtxValueCount);
                atomic_store(&isTrasferMode, 0); //正在向码牌机传输数据标志位清零
                pthread_mutex_unlock(&mtxValueCount);
                DisplayTotalCash(pBillinfo->totalPrice); //让键盘显示屏显示小票总金额
                //CASE 2代码处理结束
                break;
                               
            default:
                stepStatus = 0;
                break;

        }
    } // while end
    PrintMesgStr("[ERROR] 套接字线程已退出\n");
    WriteMessage2Errorlog("套接字线程已退出\n");
    return msg;    
}

//发送数据到键盘LED子线程
void* KeyBoardledTxThreadProcess(void *msg)
{
    pthread_mutex_lock(&mtxKeyBoardLEDdev); //加锁
    MSG* disMSG = (MSG*)msg;
    ssize_t ret = 0;
    ret = write(disMSG->fd, disMSG->buff, disMSG->len);
    // usleep(60000); //delay 60ms
    if(ret == -1) 
    {
        PrintMesgStr("[ERROR] 写入ttyUSB(mapaiKeyboard LED)设备失败\n"); 
        WriteMessage2Errorlog("写入ttyUSB(mapaiKeyboard LED)设备失败\n");
    }
    pthread_mutex_unlock(&mtxKeyBoardLEDdev); //解锁
    return msg;
}

//创建新线程发送数据到键盘LED屏
void TransferKeyBoardledDat(void *msg)
{
    pthread_t threadKeyBoardTxID;
    if( pthread_create(&threadKeyBoardTxID, NULL, KeyBoardledTxThreadProcess, msg) !=0 )
    {
        PrintMesgStr("[ERROR] 创建ketyboard led发送线程失败\n");
        WriteMessage2Errorlog("创建ketyboard led发送线程失败\n");
        return;
    }
    pthread_join(threadKeyBoardTxID, NULL);

}