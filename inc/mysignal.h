#ifndef __MYSIGNAL__H
#define __MYSIGNAL__H
#include "main.h"
void SigProcHandlerClean(int sig);
void SigProcHandlerRestart(int sig);
void SigProcHandlerMode(int sig);
void SigProcHandlerAlarm(int sig);


#endif