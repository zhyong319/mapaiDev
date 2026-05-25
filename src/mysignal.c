#include "mysignal.h"
#include "main.h"
//信号SIGINT处理函数，程序退出时清理
void SigProcHandlerClean(const int sig)
{
    PrintMesgStr("[NOTICE] 正在准备退出前的清理任务\n");

    PrintMesgStr("[NOTICE] 终止线程：ttyS0RxThreadID ... ");
    if(pthread_cancel(ttyS0RxThreadID) == 0) printf("done\n");
        else printf("failed\n");
    // PrintMesgStr("[NOTICE] Terminaled thread ttyS1RxThreadID ... ");
    // if(pthread_cancel(ttyS1RxThreadID) == 0) printf("done\n");
    //     else printf("failed\n");
    PrintMesgStr("[NOTICE] 终止线程： ttyUSBRxThreadID ... ");
    if(pthread_cancel(ttyUSBRxThreadID) == 0) printf("done\n");
        else printf("failed\n");
    PrintMesgStr("[NOTICE] 终止线程：USBHIDRxThreadID ... ");
    if(pthread_cancel(USBHIDRxThreadID) == 0) printf("done\n");
        else printf("failed\n");
    pthread_join(ttyS0RxThreadID, NULL);
    //pthread_join(ttyS1RxThreadID, NULL);
    pthread_join(ttyUSBRxThreadID, NULL);
    pthread_join(USBHIDRxThreadID, NULL);

    free(pttyS0RxBuff);
    PrintMesgStr("[NOTICE] 释放内存：pttyS0RxBuff ... done\n");
    // free(pttyS1RxBuff);
    // PrintMesgStr("[NOTICE] Free malloc memory pttyS1RxBuff ... done\n");
    free(pttyUSBRxBuff);
    PrintMesgStr("[NOTICE] 释放内存：pttyUSBRxBuff ... done\n");
    free(pttyUSBHIDRxBuff);
    PrintMesgStr("[NOTICE] 释放内存：pttyUSBHIDRxBuff ... done\n");
    free(pyaninfo);
    PrintMesgStr("[NOTICE] 释放内存：pyaninfo ... done\n");
    free(ptel);
    PrintMesgStr("[NOTICE] 释放内存：ptel ... done\n");
    free(pBillinfo);
    PrintMesgStr("[NOTICE] 释放内存：pBillinfo ... done\n");
    PrintMesgStr("[NOTICE] 释放MSG struct内存空间\n");
    free(ttyS0_copy);
    free(ttyS0_verMSG);
    free(ttyS0_initMSG);
    free(ttyS0_ackMSG);
    free(USBHIDdat_MSG);
    free(ttyS0_repeatMSG);
    free(socket_MSG);
    free(ttyUSB_MSG);
    free(ttyS0_MSG);
    free(ttyUSBHID_MSG);
    
    PrintMesgStr("[NOTICE] 关闭数据库\n");
    SQLite3Close(g_sqlite);// 关闭数据库
    
    PrintMesgStr("[NOTICE] 有缘江湖再见！\n");
    WriteMessage2Errorlog("前清理结束，程序退出\n");
    CloseLogFile(); //关闭日志文件
    fflush(stdout);
    exit(EXIT_SUCCESS);
}

//信号SIGHUP处理函数，让程序重新启动
void SigProcHandlerRestart(const int sig)
{
    PrintMesgStr("[NOTICE] 收到SIGHUP信号，程序将重新启动\n");
    // execvp 会替换当前进程，若执行成功则不会返回
    execvp(g_program_path, g_argv); 
    PrintMesgStr("[ERROR] 重新启动执行失败\n");   
    WriteMessage2Errorlog("重新启动执行失败\n");
}

//信号SIGUSR1处理函数, 定位多功能显示，根据g_funMode的值，实现相应的功能
void SigProcHandlerMode(const int sig)
{
    // pthread_mutex_lock(&mtxDisStatus);
    switch(atomic_load(&g_funMode))
    {
        case 0:
            atomic_store(&g_funMode, 1);
            break;
        
        case 1:
            atomic_store(&g_funMode, 0);
            break;
        
        default:
            atomic_store(&g_funMode, 0);
            break;
    }
    // pthread_mutex_unlock(&mtxDisStatus);
    PrintMesgStr("[NOTICE] 当前显示模式：%d\n", atomic_load(&g_funMode));
}


//在proc.c程序，间巡10秒后无再次响应，则函数启动，发送会员号码，激活码牌
void SigProcHandlerAlarm(const int sig) 
{
    int alarmtt = 0;
    pthread_mutex_lock(&mtxValueCount);
    alarmtt = atomic_load(&alarmTime);
    pthread_mutex_unlock(&mtxValueCount);
    if(alarmtt < 1) //重复发送会员信息，激活码牌机，超2次停止，认为码牌关机
    {    
        PrintMesgStr("[ERROR] linux ------- mapai 丢失心跳信号 %d times\n", alarmtt+1);
        WriteMessage2Errorlog("丢失心跳信号\n");
        // TransferMembers(USBHIDdat_MSG, GetMemberOrder());//发送会员信息，以激活码牌机响应
        // PrintMesgStr("[WARNING]linux ------- mapai Ttransfer member message to active mapai with USBHID\n");
        alarm(3); //开启3秒后再次提醒，一直重复
        pthread_mutex_lock(&mtxValueCount);
        atomic_fetch_add(&alarmTime, 1); //alarmTime++
        pthread_mutex_unlock(&mtxValueCount);
    }else
    {
        pthread_mutex_lock(&mtxDisStatus);
        atomic_store(&g_funMode, 2); //显示内容切换， 在任务1中显示-------
        pthread_mutex_unlock(&mtxDisStatus);
        
        pthread_mutex_lock(&mtxValueCount);
        atomic_store(&alarmTime, 0); //清零复位报警计数
        pthread_mutex_unlock(&mtxValueCount);
    // TransferMembers(&USBHIDdat_MSG, GetMemberOrder());//发送会员信息，以激活码牌机响应
        PrintMesgStr("[ERROR] linux ------- mapai 心跳信号持续丢失，码牌机或许关机离线，LED显示状态切换，当前模式：%d\n", atomic_load(&g_funMode));
        WriteMessage2Errorlog("心跳信号持续丢失，码牌机或许关机离线，LED显示状态切换\n");
    }
}