#include<stdio.h>
#include<stdlib.h>
#include<stdint.h>
#include<string.h>
#include<sys/types.h>
#include<fcntl.h>
#include<errno.h>
#include<sys/stat.h>
#include"myfile.h"
#include"main.h"
#include"myproc.h"

char* yanPathPtr = NULL; //烟文件的路径的字符串指针，数据来自main的参数
char* telPathPtr = NULL; //会员电话号文件的路径的字符串指针，数据来自main的参数
struct stat fileInfo;//定义文件信息结构体
struct _filePathStr filePathStru; //保存文件名指针，将传输给线程做为参数
/*
功能：获取yan.dat, tel.dat的文件路径
参数：来自main函数的参数
返回：无
*/
void GetFilePath(int argc, char** argv)
{
    yanPathPtr = *(argv+1);
    telPathPtr = *(argv+2);
    filePathStru.yanFilePathStr = yanPathPtr;
    filePathStru.telFilePathStr = telPathPtr;
}


/*
功能：读取yan.dat的文件内容，将将其存入烟结构体中
返回：无
*/
void GetYanInfoObject() 
{
   
    if(yanPathPtr == NULL) 
    {
        PrintMesgStr("[ERROR] 文件名 yan.csv 路径无效\n");
        WriteMessage2Errorlog("文件名 yan.csv 路径无效\n");
        exit(EXIT_FAILURE);
    }
    //打开yan.dat文件
    int filefd = open(yanPathPtr, O_RDONLY);//打开yan.dat文件
    if(filefd == -1)
    {
        PrintMesgStr("[ERROR] 打开 %s 失败\n", yanPathPtr);
        WriteMessage2Errorlog("打开yan.csv文件失败\n");
        PrintMesgStr("[ERROR] %s\n", strerror(errno));
        exit(EXIT_FAILURE);
    }
    memset(&fileInfo, 0, sizeof(fileInfo)); //清空结构体
    int yanstat = stat(yanPathPtr, &fileInfo); //读取文件大小，根据文件大小创建堆空间
    if(yanstat !=0) //文件不存在或者打开失败
    {
        PrintMesgStr("[ERROR] 获取 yan.csv 文件信息失败\n");
        WriteMessage2Errorlog("获取 yan.csv 文件信息失败\n");
        PrintMesgStr("[ERROR]  %s\n", strerror(errno));
        exit(EXIT_FAILURE); 
    }

    uint8_t *pfilebuff = (uint8_t*)malloc(fileInfo.st_size);//创建堆内存空间
    if(pfilebuff == NULL) //如果堆空间创建失败
    {
        PrintMesgStr("[ERROR] %s 申请内存空间失败\n", yanPathPtr);
        WriteMessage2Errorlog("申请内存空间失败\n");
        PrintMesgStr("[ERROR] %s\n", strerror(errno));
        exit(EXIT_FAILURE);
    }
    memset(pfilebuff, 0, fileInfo.st_size); //对申请的堆空间进行清零
    int rflag = read(filefd, pfilebuff, fileInfo.st_size);//读取文件内容
    if(rflag == -1)
    {
        PrintMesgStr("[ERROR] %s 读取文件失败\n", yanPathPtr);
        WriteMessage2Errorlog("读取yan.csv文件失败\n");
        PrintMesgStr("[ERROR] %s\n", strerror(errno));
        exit(EXIT_FAILURE);
    }
    quantity = GetYanFileItem(pfilebuff, fileInfo.st_size); //获取烟数据文本的总条数
    pyaninfo = ConvertFile2Struc(pfilebuff, fileInfo.st_size, quantity); //将导入的文件转为结构体变量
    if(pyaninfo == NULL)
    {
        PrintMesgStr("[ERROR] pyaninfo指向无效的内存地址，程序终止\n");
        exit(EXIT_FAILURE);
    }
    // PrintMesgStr("\n********* print yan infomation... *************\n");
    // for(uint16_t ii=0; ii<quantity; ii++) //print load yan.dat file for debug
    // {
    //     PrintMesgStr("SN: %3d  ", ii);
    //     for(uint16_t zz=0; zz<13; zz++)
    //     {
    //        // PrintMesgStr("%02x ", yaninfo[ii].ean13[zz]);
    //        PrintMesgStr("%c", (*(pyaninfo+ii))->ean13[zz]);
    //     }
    //     PrintMesgStr("    ");
    //     for(uint16_t yy=0; yy<7; yy++)
    //     {
    //         PrintMesgStr("%c", (*(pyaninfo+ii))->price[yy]);
    //     }
    //     //PrintMesgStr("\n");
    //  PrintMesgStr("\n");   
    // }
    // PrintMesgStr("########## print terminal! #############\n"); 

    PrintMesgStr("[NOTICE]  < %s > 读取成功, 大小： %ld 字节, 总记录： %ld\n", yanPathPtr,fileInfo.st_size, quantity);
    free(pfilebuff);
    pfilebuff = NULL; 
    close(filefd);
}

/*
功能：读取tel.dat的文件内容，将将其存入烟结构体中
返回：无
*/
void GetTelInfoObject()
{   // 打开 TEL.DAT
    int telfilefd = open(telPathPtr, O_RDONLY); // 打开 TEL.DAT
    if(telfilefd == -1)
    {
        PrintMesgStr("[ERROR] 打开 %s 失败\n", telPathPtr);
        WriteMessage2Errorlog("打开tel.csv文件失败\n");
        PrintMesgStr("[ERROR] %s\n", strerror(errno));
        exit(EXIT_FAILURE);
    }
    struct stat fileTelInfo;
    memset(&fileTelInfo, 0, sizeof(fileTelInfo));
    int telstat = stat(telPathPtr, &fileTelInfo);
    if(telstat !=0)
    {
        PrintMesgStr("[ERROR] 获取 %s 文件信息失败\n", telPathPtr);
        WriteMessage2Errorlog("获取tel.csv文件信息失败\n");
        PrintMesgStr("[ERROR] %s\n", strerror(errno));
    }
    uint8_t *pfileteldatbuff = (uint8_t*)malloc(fileTelInfo.st_size);
    if(pfileteldatbuff == NULL)
    {
        PrintMesgStr("[ERROR] 申请 %s 内存空间失败\n", telPathPtr);
        WriteMessage2Errorlog("申请 pfileteldatbuff 内存空间失败\n");
        PrintMesgStr("[ERROR] %s\n", strerror(errno));
        exit(EXIT_FAILURE);
    }
    int rtelflag = read(telfilefd, pfileteldatbuff, fileTelInfo.st_size);//读取电话号码文件内容
    if(rtelflag == -1)
    {
        PrintMesgStr("[ERROR] 读取 %s 失败\n", telPathPtr);
        WriteMessage2Errorlog("读取tel.csv文件失败\n");
        PrintMesgStr("[ERROR] %s\n", strerror(errno));
        
        exit(EXIT_FAILURE);
    }
    maxMemberItem = GetMemberItemCount(pfileteldatbuff, fileTelInfo.st_size);
    ptel = GetMemberItemContent(pfileteldatbuff, fileTelInfo.st_size);
    if(ptel == NULL)
    {
        PrintMesgStr("[ERROR] ptel指向无效的内存地址，程序终止\n");
        WriteMessage2Errorlog("ptel指向无效的内存地址，程序终止\n");
        exit(EXIT_FAILURE);
    }
    // for(uint8_t ii=0; ii<maxMemberItem; ii++)
    // {
    //     PrintMesgStr("tel %d: ", ii);
    //     for(uint8_t offset=0; offset<11; offset++)
    //     {
    //         PrintMesgStr("%c", (*(ptel+ii))->tel[offset]);
    //     }
    //     PrintMesgStr("\n");
    // }
    PrintMesgStr("[NOTICE]  < %s > 读取成功, 大小： %ld 字节, 总记录： %d\n", telPathPtr,fileTelInfo.st_size, maxMemberItem);
    free(pfileteldatbuff);
    pfileteldatbuff = NULL;
    close(telfilefd);
}

