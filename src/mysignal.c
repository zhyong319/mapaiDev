#include "mysignal.h"
#include "main.h"
//信号SIGINT处理函数，程序退出时清理
void SigProcHandlerClean(int sig)
{
    PrintMesgStr("[NOTICE] Ready to cleanup befor exit \n");

    PrintMesgStr("[NOTICE] Terminaled thread ttyS0RxThreadID ... ");
    if(pthread_cancel(ttyS0RxThreadID) == 0) printf("done\n");
        else printf("failed\n");
    // PrintMesgStr("[NOTICE] Terminaled thread ttyS1RxThreadID ... ");
    // if(pthread_cancel(ttyS1RxThreadID) == 0) printf("done\n");
    //     else printf("failed\n");
    PrintMesgStr("[NOTICE] Terminaled thread ttyUSBRxThreadID ... ");
    if(pthread_cancel(ttyUSBRxThreadID) == 0) printf("done\n");
        else printf("failed\n");
    PrintMesgStr("[NOTICE] Terminaled thread USBHIDRxThreadID ... ");
    if(pthread_cancel(USBHIDRxThreadID) == 0) printf("done\n");
        else printf("failed\n");
    pthread_join(ttyS0RxThreadID, NULL);
    //pthread_join(ttyS1RxThreadID, NULL);
    pthread_join(ttyUSBRxThreadID, NULL);
    pthread_join(USBHIDRxThreadID, NULL);

    free(pttyS0RxBuff);
    PrintMesgStr("[NOTICE] Free malloc memory pttyS0RxBuff ... done\n");
    // free(pttyS1RxBuff);
    // PrintMesgStr("[NOTICE] Free malloc memory pttyS1RxBuff ... done\n");
    free(pttyUSBRxBuff);
    PrintMesgStr("[NOTICE] Free malloc memory pttyUSBRxBuff ... done\n");
    free(pttyUSBHIDRxBuff);
    PrintMesgStr("[NOTICE] Free malloc memory pttyUSBHIDRxBuff ... done\n");
    free(pyaninfo);
    PrintMesgStr("[NOTICE] Free malloc memory pyaninfo ... done\n");
    free(ptel);
    PrintMesgStr("[NOTICE] Free malloc memory ptel ... done\n");
    free(pBillinfo);
    PrintMesgStr("[NOTICE] Free malloc memory pBillinfo ... done\n");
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
    PrintMesgStr("[NOTICE] Free MSG struct ... done\n");
    PrintMesgStr("[NOTICE] Memory was free Done\n");

    SQLite3Close(g_sqlite);// 关闭数据库
    PrintMesgStr("[NOTICE] Closed SQLite3\n");
    PrintMesgStr("[NOTICE] bye bye bye\n");
    fflush(stdout);
    exit(EXIT_SUCCESS);
}

//信号SIGHUP处理函数，让程序重新启动
void SigProcHandlerRestart(int sig)
{
    PrintMesgStr("[NOTICE] Catch SIGHUP, process will be restart ...\n");
    // execvp 会替换当前进程，若执行成功则不会返回
    execvp(g_program_path, g_argv); 
    PrintMesgStr("[ERROR] process restart failed\n");   
}

//信号SIGUSR1处理函数, 定位多功能显示，根据g_funMode的值，实现相应的功能
void SigProcHandlerMode(int sig)
{
    pthread_mutex_lock(&mtxDisStatus);
    g_funMode++;
    if(g_funMode > 2) 
    {
        g_funMode = 0;
    }
    pthread_mutex_unlock(&mtxDisStatus);
    PrintMesgStr("[NOTICE] CURRENT DISPLAY MODE:  %d\n", g_funMode);
}


//在proc.c程序，间巡10秒后无再次响应，则函数启动，发送会员号码，激活码牌
void SigProcHandlerAlarm(int sig) 
{
    int alarmtt = 0;
    pthread_mutex_lock(&mtxValueCount);
    alarmtt = alarmTime;
    pthread_mutex_unlock(&mtxValueCount);
    if(alarmtt < 1) //重复发送会员信息，激活码牌机，超2次停止，认为码牌关机
    {    
        PrintMesgStr("[ERROR] linux ------- mapai Loss tick signal %d times\n", alarmtt+1);
        // TransferMembers(USBHIDdat_MSG, GetMemberOrder());//发送会员信息，以激活码牌机响应
        // PrintMesgStr("[WARNING]linux ------- mapai Ttransfer member message to active mapai with USBHID\n");
        alarm(3); //开启3秒后再次提醒，一直重复
        pthread_mutex_lock(&mtxValueCount);
        alarmTime++;
        pthread_mutex_unlock(&mtxValueCount);
    }else
    {
        pthread_mutex_lock(&mtxDisStatus);
        g_funMode = 2; //显示内容切换， 在任务1中显示-------
        pthread_mutex_unlock(&mtxDisStatus);
        
        pthread_mutex_lock(&mtxValueCount);
        alarmTime = 0; //清零复位报警计数
        pthread_mutex_unlock(&mtxValueCount);
    // TransferMembers(&USBHIDdat_MSG, GetMemberOrder());//发送会员信息，以激活码牌机响应
        PrintMesgStr("[ERROR] linux ------- mapai Still loss tick signal, Mapai device offline, display mode changed. CRRENT MODE: %d\n", g_funMode);
    }
}