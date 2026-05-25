/*
线程名称与功能说明：
ttyS0接口接收码牌机过来的数据
ttyS1接口接收收银机小票数据
ttyUSB接口接收小键盘过来的数据
ttyS3,接USBHID模块
*/

/*
 * 1、程序启动后，应有7个线程，才能认为正常工作，如何小于7个线程，应当注意，排查故障
 * 2、由于码牌机启动完成后，USB HID模块才正常工作，所以开机顺序应为 1）码牌  2）LINUX主机
 */

/*
linux信号与功能执行
+---------- --+----------------------------------+
|    SIGINT       | 退出程序，并清理内存           |
+-------------+----------------------------------+
|    SIGHUP      | 重新启动进程                   |
+-------------+----------------------------------+
|    SIGUSR1     | 键盘LED显示调试符号及符加功能   |
+-------------+----------------------------------+
|    SIGALRM    | 定时检查码牌是否在线             |
+-------------+----------------------------------+
*/

#include "main.h"

BILLINFO *pBillinfo;//指向小票数据结构的指针
YANINFO *pyaninfo;//指向烟结构体的指针
TEL *ptel; //定义指向电话号码二维数组的指针
size_t quantity = 0; //保存卷烟数据导入时的条码总数
MSG* ttyS0_copy = NULL; //保存键盘发送过来的信息
MSG* ttyS0_verMSG = NULL; //保存生成的版本回复信息
MSG* ttyS0_initMSG = NULL; //保存生成的初始化回复信息
MSG* ttyS0_ackMSG = NULL; //保存生成的间巡回复信息
MSG* USBHIDdat_MSG = NULL; //保存usbhid要发送的信息，即模拟键盘生成的数据，通过USB口发往码牌机
MSG* ttyS0_repeatMSG = NULL;//保存回复码牌机响应的数据，在主程序中调用，多次发送，以防码牌机离线
MSG* socket_MSG = NULL; // 保存网络接口发过来的数据，fd=clinet端， linux主机在网络通讯中是server,收银机是client
MSG* ttyUSB_MSG = NULL;
MSG* ttyS0_MSG = NULL;
MSG* ttyUSBHID_MSG = NULL;

uint8_t *pttyS0RxBuff =NULL;
uint8_t *pttyUSBRxBuff =NULL;
uint8_t *pttyUSBHIDRxBuff =NULL;
uint8_t stepRepeatMSGCount = 0; //记录重复发送消息的次数
 
char** g_argv; //保存传入的参数
char* g_program_path; //保存传入的程序路径
int g_argc; //保存传入的参数总数

atomic_int g_funMode;//在任务1中多模式计数， =0：显示时间  =1：显示字符与编码  =2：显示------
atomic_int alarmTime; //对超时报警的次数进行计数，超3 次停止
atomic_bool isTrasferMode; //是否正处于linux向码牌机传送收银信息  1=是   0=否
atomic_bool isCashMode; //是否处于收银模式，1=是， 0=否， 意思是说有无收银机数据送到码牌机，有则主程序暂停时间显示
atomic_bool usbhidDataValid; //USBHID接收到有效数据标志

pthread_mutex_t mtxMapaiStatus; //码牌机状态锁
pthread_mutex_t mtxDisStatus; //键盘LED显示状态锁
pthread_mutex_t mtxValueCount; //普通变量锁
pthread_mutex_t mtxUSBdat; //USB数据锁
pthread_mutex_t mtxMapaidat; //码码牌机数据锁
pthread_mutex_t mtxCPYdata; //复制数据时加锁
pthread_mutex_t mtxKeyBoardLEDdev; // keyboard led显示设备
uint16_t DEBUG; //调试开关
// #define DEBUG //打开调试信息


int main(int argc, char *argv[])
{
    prctl(PR_SET_NAME, (unsigned long)"master", 0, 0, 0);
    g_argc = argc;
    g_program_path = argv[0];
    g_argv = argv;
    DEBUG = 0;
    if(argc == 4)
    {
        if(strcmp(argv[3], "debug") == 0) //最后一个参数为DEBUG字符串时
        {
            DEBUG = 1;
        } else DEBUG = 0;
    }

    if((argc < 2) || (argc > 5))
    {
        PrintMesgStr("[ERROR] 程序参数错误，请检查后重新启动\n");
        PrintMesgStr("[NOTICE] 正确的参数格式： /path/mapai.out  /path/yan.dat  /opt/mapai/tel.dat\n");
        exit(EXIT_FAILURE);
    }
    const char* compileInfo = "| Compiled by zhyong, Email:zhyong319@163.com";
    printf("%s\n", "+-----------------------------------------------+");
    printf("%s\t%s\n",compileInfo, "|");
    printf("%s\n", "+-----------------------------------------------+");
    printf("%s\t\t\t%s\n",__GCC_VER__, "|");
    printf("%s\n", "+-----------------------------------------------+");
    printf("%s\t\t\t%s\n",   __MAPAIVER__,"|");
    printf("%s\n", "+-----------------------------------------------+");
    printf("%s\t\t\t%s\n",   __ORANGEPI__,"|");
    printf("%s\n", "+-----------------------------------------------+");
    printf("%s%d.%d.%d\t\t\t\t%s\n",   "| DEV: Version ", VerMajor, VerMinor, VerPath, "|");
    printf("%s\n", "+-----------------------------------------------+");
    printf("%s\t%d\t\t\t\t\t%s\n","| PID: ", getpid(),"|");
    printf("%s\n", "+-----------------------------------------------+");

    OpenLogFile(); //打开错误日志文件
    WriteMessage2Errorlog("系统已启动\n");
    
    //申请内存空间
    ttyS0_copy = (MSG*)malloc(sizeof(MSG) + sizeof(uint8_t) * TTYS0RXBUFFSIZE); //保存键盘发送过来的信息
    ttyS0_verMSG = (MSG*)malloc(sizeof(MSG) + sizeof(uint8_t) * TTYS0RXBUFFSIZE); //保存生成的版本回复信息
    ttyS0_initMSG = (MSG*)malloc(sizeof(MSG) + sizeof(uint8_t) * TTYS0RXBUFFSIZE); //保存生成的初始化回复信息
    ttyS0_ackMSG = (MSG*)malloc(sizeof(MSG) + sizeof(uint8_t) * TTYS0RXBUFFSIZE); //保存生成的间巡回复信息
    USBHIDdat_MSG = (MSG*)malloc(sizeof(MSG) + sizeof(uint8_t) * USBHIDBUFFSIZE); //保存usbhid要发送的信息，即模拟键盘生成的数据，通过USB口发往码牌机
    ttyS0_repeatMSG = (MSG*)malloc(sizeof(MSG) + sizeof(uint8_t) * TTYS0RXBUFFSIZE);//保存回复码牌机响应的数据，在主程序中调用，多次发送，以防码牌机离线
    socket_MSG = (MSG*)malloc(sizeof(MSG) + sizeof(uint8_t)* SOCKETBUFFSIZE); // 保存网络接口发过来的数据，fd=clinet端， linux主机在网络通讯中是server,收银机是client
    ttyUSB_MSG = (MSG*)malloc(sizeof(MSG) + sizeof(uint8_t) * TTYUSBRXBUFFSIZE);
    ttyS0_MSG = (MSG*)malloc(sizeof(MSG) + sizeof(uint8_t) * TTYS0RXBUFFSIZE);
    ttyUSBHID_MSG = (MSG*)malloc(sizeof(MSG) + sizeof(uint8_t) * USBHIDBUFFSIZE);
    if(ttyS0_copy == NULL) {PrintMesgStr("[ERROR] malloc MSG struct failed\n"); WriteMessage2Errorlog("申请MSG结构体失败\n"); return EXIT_FAILURE;}
    if(ttyS0_verMSG == NULL) {PrintMesgStr("[ERROR] malloc MSG struct failed\n"); WriteMessage2Errorlog("申请MSG结构体失败\n"); return EXIT_FAILURE;}
    if(ttyS0_initMSG == NULL) {PrintMesgStr("[ERROR] malloc MSG struct failed\n"); WriteMessage2Errorlog("申请MSG结构体失败\n"); return EXIT_FAILURE;}
    if(ttyS0_ackMSG == NULL) {PrintMesgStr("[ERROR] malloc MSG struct failed\n"); WriteMessage2Errorlog("申请MSG结构体失败\n"); return EXIT_FAILURE;}
    if(USBHIDdat_MSG == NULL) {PrintMesgStr("[ERROR] malloc MSG struct failed\n"); WriteMessage2Errorlog("申请MSG结构体失败\n"); return EXIT_FAILURE;}
    if(ttyS0_repeatMSG == NULL) {PrintMesgStr("[ERROR] malloc MSG struct failed\n"); WriteMessage2Errorlog("申请MSG结构体失败\n"); return EXIT_FAILURE;}
    if(socket_MSG == NULL) {PrintMesgStr("[ERROR] malloc MSG struct failed\n"); WriteMessage2Errorlog("申请MSG结构体失败\n"); return EXIT_FAILURE;}
    if(ttyUSB_MSG == NULL) {PrintMesgStr("[ERROR] malloc MSG struct failed\n"); WriteMessage2Errorlog("申请MSG结构体失败\n"); return EXIT_FAILURE;}
    if(ttyS0_MSG == NULL) {PrintMesgStr("[ERROR] malloc MSG struct failed\n"); WriteMessage2Errorlog("申请MSG结构体失败\n"); return EXIT_FAILURE;}
    if(ttyUSBHID_MSG == NULL) {PrintMesgStr("[ERROR] malloc MSG struct failed\n"); WriteMessage2Errorlog("申请MSG结构体失败\n"); return EXIT_FAILURE;}
    //初始化原子量
    PrintMesgStr("[NOTICE] 初始化原子变量\n");
    atomic_init(&g_funMode, 0);
    atomic_init(&alarmTime, 0);
    atomic_init(&usbhidDataValid, 0);
    atomic_init(&isTrasferMode, 0);
    atomic_init(&isCashMode, 0);
    // atomic_init(&usbhidDataValidFlag, 0);
    
    //初始化互拆锁
    PrintMesgStr("[NOTICE] 初始化互斥锁\n");
    MutexInit(&mtxDevComm); 
    MutexInit(&mtxMapaiStatus);
    MutexInit(&mtxDisStatus);
    MutexInit(&mtxValueCount);

    MutexInit(&mtxUSBdat);
    MutexInit(&mtxMapaidat);
    MutexInit(&mtxCPYdata);
    MutexInit(&mtxKeyBoardLEDdev);
    /*------ SQLite3 ------*/
    if(SQLite3Open()) //失败，直接退出程序
    {
        exit(EXIT_FAILURE);
    }
    /*------ SQLite3 结束-----*/
  
    //get file path
    GetFilePath(argc, argv);
    //加载分析 yan.dat file
    GetYanInfoObject();
    //加载并分析 tel.dat file
    GetTelInfoObject();

    //初始化网络配置
  
    OpenSocket();
    if( pthread_create(&socketThreadID, NULL, SocketThreadProcess, socket_MSG) !=0) 
    {
        PrintMesgStr("[ERROR] 创建网络通信线程失败，程序终止\n");     
        WriteMessage2Errorlog("创建网络通信线程失败，程序终止\n");   
        exit(EXIT_FAILURE);
    }
    PrintMesgStr("[OK] 创建网络通信线程成功\n");

    /*
        初始化串口设备
        配置串口
        */
    OpenUart(UARTUSB, &ttyUSBFD);//ttyUSB接口接收小键盘过来的数据
    InitUart(ttyUSBFD, B9600);
    // MSG ttyUSB_MSG;
    ttyUSB_MSG->fd = ttyUSBFD;
    //向键盘发送显示数据，让其显示屏显示boot...
    DisplayLEDClear(); //先清屏
    DisplayLEDWelcom(); //发送boot....

    OpenUart(UART0, &ttyS0FD);//ttyS0接口接收码牌机过来的数据
    InitUart(ttyS0FD, B9600);
    // MSG ttyS0_MSG;
    ttyS0_MSG->fd = ttyS0FD;
    ttyS0_ackMSG->fd = ttyS0FD;
    ttyS0_verMSG->fd = ttyS0FD;
    ttyS0_initMSG->fd = ttyS0FD;
    memcpy(ttyS0_copy, ttyS0_MSG, sizeof(MSG) + sizeof(uint8_t) * TTYS0RXBUFFSIZE); //复制生成一个ttyS0副本，方便后续模拟键盘数据发送到码牌机

    // OpenUart(UART1, &ttyS1FD);//ttyS1接口接收收银机小票数据
    // InitUart(ttyS1FD, B115200);
    // MSG ttyS1;
    // ttyS1.fd = ttyS1FD;

    OpenUart(UART3, &USBHIDFD); //ttyS3,接USBHID模块
    InitUart(USBHIDFD, B9600);
    // MSG ttyUSBHID;
    ttyUSBHID_MSG->fd = USBHIDFD; //此结构体保存接收数据
    USBHIDdat_MSG->fd = USBHIDFD; //此结构体保存发送数据


    //创建ttyS0接收线程,码牌机过来的数据（版本、TICK、初始化等信息）
    //通过ttyS0的发送线程，发送模拟码牌机原机键盘响应码牌机
    pttyS0RxBuff = (uint8_t*)malloc(TTYS0RXBUFFSIZE);
    if(pttyS0RxBuff == NULL)
    {
        PrintMesgStr("[ERROR] 申请pttyS0Buff内存空间失败，程序终止\n");
        WriteMessage2Errorlog("申请pttyS0Buff内存空间失败，程序终止\n");
        PrintMesgStr("[ERROR] %s\n", strerror(errno));
        exit(EXIT_FAILURE);
    }
    memset(pttyS0RxBuff, 0, TTYS0RXBUFFSIZE);
    if( pthread_create(&ttyS0RxThreadID, NULL, TTYS0RxThreadProcess, ttyS0_MSG) !=0) 
    {
        PrintMesgStr("[ERROR] 创建码牌机监听线程失败，程序终止\n");   
        WriteMessage2Errorlog("创建码牌机监听线程失败，程序终止\n");   
        exit(EXIT_FAILURE);
    }
    PrintMesgStr("[OK] 创建码牌机监听线程成功\n");


    //创建ttyusb接收线程，即按下键盘后，键盘发到linux主机的数据
    pttyUSBRxBuff = (uint8_t*)malloc(TTYUSBRXBUFFSIZE);
    if(pttyUSBRxBuff == NULL)
    {
        PrintMesgStr("[ERROR] 申请pttyUSBRxBuff内存空间失败，程序终止\n");
        WriteMessage2Errorlog("申请pttyUSBRxBuff内存空间失败，程序终止\n");
        PrintMesgStr("[ERROR] %s\n", strerror(errno));
        exit(EXIT_FAILURE);
    }
    memset(pttyUSBRxBuff, 0, TTYUSBRXBUFFSIZE);
    if( pthread_create(&ttyUSBRxThreadID, NULL, TTYUSBRxThreadProcess, ttyUSB_MSG) !=0) 
    {
        PrintMesgStr("[ERROR] 创建码牌机键盘通讯线程失败，程序终止\n");   
        WriteMessage2Errorlog("创建码牌机键盘通讯线程失败，程序终止\n");    
        exit(EXIT_FAILURE);
    }
    PrintMesgStr("[OK] 创建码牌机键盘通讯线程成功\n");

    pBillinfo = (BILLINFO*)malloc(sizeof(BILLINFO)); //创建pbillinfo，指向收银机过来的小票数据结构
    if(pBillinfo == NULL)
    {
        PrintMesgStr("[ERROR] 申请pBillinfo结构体内存空间失败，程序终止\n");
        WriteMessage2Errorlog("申请pBillinfo结构体内存空间失败，程序终止\n");
        PrintMesgStr("[ERROR]  %s\n", strerror(errno));
        exit(EXIT_FAILURE);
    }
    memset(pBillinfo, 0, sizeof(BILLINFO)); //清空空间

    //创建USB HID模块接收线程， USB HID模块过来的数据， 模拟USB键盘数据发送到码牌机
    //模拟USB键盘，实现快速发送数据到码牌机，条码类无小数点的用USB HID发送。有小数点的，通过模拟码牌机原键盘发送数据到码牌机
    pttyUSBHIDRxBuff = (uint8_t*)malloc(USBHIDBUFFSIZE);
    if(pttyUSBHIDRxBuff == NULL)
    {
        PrintMesgStr("[ERROR] 申请USBHIDBUFFSIZE结构体空间失败，程序终止\n");
        WriteMessage2Errorlog("申请USBHIDBUFFSIZE结构体空间失败，程序终止\n");
        PrintMesgStr("[ERROR] %s\n", strerror(errno));
        exit(EXIT_FAILURE);
    }
    memset(pttyUSBHIDRxBuff, 0, USBHIDBUFFSIZE);
    if( pthread_create(&USBHIDRxThreadID, NULL, USBHIDRxThreadProcess, ttyUSBHID_MSG) !=0) 
    {
        PrintMesgStr("[ERROR] 创建USB HID通讯线程失败，程序终止\n");  
        WriteMessage2Errorlog("创建USB HID通讯线程失败，程序终止\n");
        PrintMesgStr("[ERROR] %s\n", strerror(errno));     
        exit(EXIT_FAILURE);
    }
    PrintMesgStr("[OK] 创建USB HID通讯线程成功\n");

    atomic_store(&usbhidDataValid, 0); //将原子变量先清零
    PrintMesgStr("[OK] 复位USB HID模块\n");
    GenerateUSBHIDResetMsg(USBHIDdat_MSG); //软件复位USB HID
    USBHIDtransferDat(USBHIDdat_MSG);
    for(int16_t ii = 0; ii<2; ii++)  //2秒内进行判断，超时就跳出
    {
       if(atomic_load(&usbhidDataValid) == 1)
       {
            if(ttyUSBHID_MSG->buff[6] == 0) 
            {
                PrintMesgStr("[WARNING] USB HID模块复位时没有响应回复，请检查模块是否正常\n");
            } else if(ttyUSBHID_MSG->buff[6] == 1) PrintMesgStr("[OK] USB HID复位成功\n");
                else PrintMesgStr("[WARNING] USB HID未知故障，0x%x\n", ttyUSBHID_MSG->buff[6]);
            break; //跳出for
       }
       sleep(1);
    }
    if(atomic_load(&usbhidDataValid) == 0)
    {
        PrintMesgStr("[WARNING] USB HID模块复位时没有响应回复，请注意模块是否正常\n");
    }


    PrintMesgStr("[NOTICE] 等待USB HID模块响应回复\n");
    GenerateUSBHIDCmdGetInfoMsg(USBHIDdat_MSG); //获取USB HID 芯片版本、状态等信息
    atomic_store(&usbhidDataValid, 0); //将原子变量先清零
    USBHIDtransferDat(USBHIDdat_MSG);
    for(int16_t ii = 0; ii<3; ii++)  //3秒内进行判断，超时就跳出
    {
       if(atomic_load(&usbhidDataValid) == 1)
       {
            if(ttyUSBHID_MSG->buff[6] == 0) 
            {
                PrintMesgStr("[WARNING] USB HID模块获取芯片版本时没有响应回复，跳过该检查\n");
            } else if(ttyUSBHID_MSG->buff[6] == 1) PrintMesgStr("[OK] USB HID模块连接成功\n");
                else PrintMesgStr("[WARNING] USB HID未知故障，0x%x\n", ttyUSBHID_MSG->buff[6]);
            break; //跳出for
       }
       sleep(1);
    }
    if(atomic_load(&usbhidDataValid) == 0)
    {
        PrintMesgStr("[WARNING] USB HID模块获取芯片版本没有响应回复，请注意模块是否正常\n");
    }
    
    

    //创建文件是否修改检查线程，检查yan.dat与tel.dat文件
    GetFilePath(argc, argv); //获取传入main函数的yan.dat与tel.dat路径字符串
    if( pthread_create(&fileModifyThreadID, NULL, FileModifyThreadProcess, &filePathStru) !=0) 
    {
        PrintMesgStr("[ERROR] 创建监视文件修改线程失败，程序终止\n");   
        WriteMessage2Errorlog("创建监视文件修改线程失败，程序终止\n");    
        exit(EXIT_FAILURE);
    }
    PrintMesgStr("[OK] 创建监视文件修改线程成功\n");

    //设置sigint信号，程序退出并清理
    struct sigaction sa1;
    sigemptyset(&sa1.sa_mask);
    sa1.sa_handler = SigProcHandlerClean; 
    sa1.sa_flags = 0; // 无特殊标志
    // 设置 SIGINT 处理行为
    if (sigaction(SIGINT, &sa1, NULL) == -1) 
    {
        PrintMesgStr("[ERROR] 注册SIGINT信号失败\n");
        WriteMessage2Errorlog("注册SIGINT信号失败\n");
        exit(EXIT_FAILURE);
    }
    else PrintMesgStr("[OK] 注册SIGINT信号成功\n");
    
    //设置sighup信号，程序重新启动
    struct sigaction sa2;
    sigemptyset(&sa2.sa_mask);
    sa2.sa_handler = SigProcHandlerRestart;
    sa2.sa_flags = 0; // 无特殊标志
    if (sigaction(SIGHUP, &sa2, NULL) == -1) 
    {
        PrintMesgStr("[ERROR] 注册SIGHUP信号失败 \n");
        WriteMessage2Errorlog("注册SIGHUP信号失败\n");
        exit(EXIT_FAILURE);
    }
    else PrintMesgStr("[OK] 注册SIGINT信号成功\n");
    
    //设置sigusr1信号，启用其他附加功能，包括调试输出等信息，视具体代码实现
    struct sigaction sa3;
    sigemptyset(&sa3.sa_mask);
    sa3.sa_handler = SigProcHandlerMode;
    sa3.sa_flags = 0; // 无特殊标志
    if (sigaction(SIGUSR1, &sa3, NULL) == -1) 
    {
        PrintMesgStr("[ERROR] 注册SIGUSR1信号失败\n");
        WriteMessage2Errorlog("注册SIGUSR1信号失败\n");
        exit(EXIT_FAILURE);
    }
    else PrintMesgStr("[OK] 注册SIGUSR1信号成功\n");

   //设置sigusr1信号，启用其他附加功能，包括调试输出等信息，视具体代码实现
    struct sigaction sa4;
    sigemptyset(&sa4.sa_mask);
    sa4.sa_handler = SigProcHandlerAlarm;
    sa4.sa_flags = 0; // 无特殊标志
    if (sigaction(SIGALRM, &sa4, NULL) == -1) 
    {
        PrintMesgStr("[ERROR] 注册SIGALRM信号失败\n");
        WriteMessage2Errorlog("注册SIGALRM信号失败\n");
        exit(EXIT_FAILURE);
    }
    else PrintMesgStr("[OK] 注册SIGALRM信号成功\n");
//////////////////////////////////////////////

    DisplayLEDClear(); //对键盘显示屏清屏
//////////////////////////////////////////////////////////////////////////
    
    uint8_t task = 0; //任务编号，SWITCH根据此选择 
    #define TASKNUM  3 //总任务数
    uint8_t taskCount[TASKNUM] = {0,0,0}; //每个任务执行次数记数 ，
    uint8_t taskCountMin = 0; //最小值记录
    uint8_t taskCountMax = 0;//记录最大值有多少个
    #define TASKCOUNTMAXVALUE 5 //记数的最大值，不得超过0XFF，超过0XFF会溢出
    sleep(2);
    PrintMesgStr("[NOTICE] 码牌机准备就绪\n");
    while (1)
    { 
        switch(task) //任务选择
        {
            case 0: //初始化，根据情景选择执行的任务， 1=键盘LED刷新时间  2=对码牌机进行响应重复发送 3=对创建的线程是否存活进行检测
                //确定下一次任务是哪个
                taskCountMin = 0xff;
                taskCountMax = 0; 
                uint8_t index; //记录最小值在数组中的索引值
                for(uint8_t ii=0; ii<TASKNUM; ii++) //找到最大值为0xff的个数
                {
                    if(taskCount[ii] == 0xff) taskCountMax++;
                    if(taskCountMax >= TASKNUM)  //如果全部都为0XFF，重置0，重新开始
                    {
                        for(uint8_t ii=0; ii<TASKNUM; ii++)
                        {
                            taskCount[ii] = 0;
                            taskCountMax = 0;
                        }
                    }
                   
                }
              //  PrintMesgStr("taskCount[x]: %d, %d ,%d\n", taskCount[0],taskCount[1],taskCount[2]);
                for(uint8_t ii=0; ii<TASKNUM; ii++) //找到最小值,值小者，为执行下次的任务
                {
                    if(taskCount[ii] <= taskCountMin)
                    {
                        taskCountMin = taskCount[ii];
                        index = ii;
                    }
                }
                task = index + 1;
                break;
            case 1: //任务1：显示时间，或者在离线时，显示-----
             //   PrintMesgStr("task 1: running\n");
                task = 0;
                taskCount[0]++;
                if(taskCount[0] == TASKCOUNTMAXVALUE) taskCount[0] = 0xff;//计数到指定值后，置0XFF，计数值不能为0xff
                pthread_mutex_lock(&mtxDisStatus);
                if((!atomic_load(&isCashMode)) && (atomic_load(&g_funMode) == 0))
                {
                   
                    DisplayLEDTime(); //向LED显示屏刷新时间
                }
                else if((!atomic_load(&isCashMode)) && (atomic_load(&g_funMode) == 1))
                {
                    DisplayLEDTest(); //向LED显示字符与数字的对应
                    
                } 
                else if(atomic_load(&g_funMode) == 2)
                {
                    DisplayLEDLine(); //向LED显示------
                }
                pthread_mutex_unlock(&mtxDisStatus);
                break;

            case 2: //任务2：收到码牌机TICK信号，重复5次发送TICK回复信号
              //  PrintMesgStr("task 2: running\n");
                task = 0;
                taskCount[1]++; 
                if(taskCount[1] == TASKCOUNTMAXVALUE) taskCount[1] = 0xff;//计数到指定值后，置0XFF，计数值不能为0xff
                if((ttyS0_repeatMSG->len > 0) && (stepRepeatMSGCount < stepRepeatMSGCountMAX))
                { //重复  ,在收到码牌机DEVINFO信息时，将ttyS0_repeatMSG清零，等待TICK信号后，重新开始
                    stepRepeatMSGCount++;
                    PrintDebugMesgStr("linux ------- mapai [Repeate TICK]\n");
                    TTYtransferDat(ttyS0_repeatMSG); //重复发送ASK数据
                }
                else
                    {
                        stepRepeatMSGCount = 0;
                        memset(ttyS0_repeatMSG, 0, sizeof(MSG) + sizeof(uint8_t) * TTYS0RXBUFFSIZE); //清空ttyS0_repeatMSG信息
                    }
                break;

            case 3: //对创建的线程进行检测，如果有线程崩溃，程序重新自启动
             //   PrintMesgStr("task 3: running\n");
                    
                static struct timeval tv1 = {.tv_sec = 0, .tv_usec = 0};//计时1
                static struct timeval tv2 = {.tv_sec = 0, .tv_usec = 0};//计时2
                gettimeofday(&tv2, NULL);//获取自1970年以来的秒数
                if(((tv2.tv_sec - tv1.tv_sec) >= 2) && (tv2.tv_usec - tv1.tv_usec) >= 1) //判断前后执行是否超过了2秒，方便后面每秒对进程是否存活进行判断
                {
                    tv1.tv_sec = tv2.tv_sec;
                    tv1.tv_usec = tv2.tv_usec; 
                } else break; //时间没有到，if判断不成立，提前结束 
                task = 0;
                taskCount[2]++; 
                if(taskCount[2] == TASKCOUNTMAXVALUE) taskCount[2] = 0xff; //计数到指定值后，置0XFF，计数值不能为0xff
                static u_int16_t ret = 0; //记录每次比对结果
                static uint8_t ii=0; //记录当前是几次循环查询
                switch(ii)
                {
                    case 0: //usbhid
                    case 1: //ttyusb
                    case 2: //ttyS0rx
                    case 3: //socket
                    case 4: //filemodify
                        if(pthread_kill(threadID[ii], 0) == 0) //检测线程是否存活，0表示存活
                        {
                            ret <<= 1; //向左移1位
                            ret |= 1; //最右位置1
                        }
                        else
                        {
                            ret <<= 1;
                        }
                        ii++;
                        // usleep(150000); //延时 150ms 避免频繁刷新
                        break;
                    
                        case THREADMAXNUM:
                        ii = 0; //重置状态
                        uint16_t mask = (1 << THREADMAXNUM) - 1;
                        if(ret<mask) //0X1f值为二进制11111，如果线程增加，此值也需要相应的更改
                        { //如果有一个或者多个线程没有崩溃了，程序停止运行并退出
                            DisplayLEDerror(ret); //向LED屏显示Exxx代码
                            PrintMesgStr("[ERROR] 有一个或者多个线程崩溃了，错误码：0x%04x\n",ret);
                            WriteMessage2Errorlog("有一个或者多个线程崩溃了\n");
                            PrintMesgStr("[NOTIC] 程序将重新启动，请稍候\n");
                            pthread_t pid = pthread_self(); //获取本线程的PID
                            pthread_kill(pid, SIGHUP); //发送SIGHUP信号，让程序重新启动
                            /*
                            添加线程存活检查机制：
                            1、修改 THREADMAXNUM 宏定义
                            2、在线程处理函数中添加 threadID[x] = pthread_self() 函数
                            3、修改 THREADALLLIVESTATUS 宏定义数值
                            */
                        }
                        break;
                    
                    default:
                        ii = 0; //重置状态
                        break;

                }// case3代码段内switch结束
                
            default:
                task = 0;
                break;
        } //最外层switch结束
        usleep(20000); //延时 20ms 避免频繁刷新
    } //while end
    return 0;    
}

/*
    功能：取消主程序中重复发送TICK信号
*/
void CacelRepeateTrsfer()
{
    stepRepeatMSGCount = stepRepeatMSGCountMAX;  
}