#ifndef __MYSIGNAL__H
#define __MYSIGNAL__H
#include "main.h"
void SigProcHandlerClean(const int sig);
void SigProcHandlerRestart(const int sig);
void SigProcHandlerMode(const int sig);
void SigProcHandlerAlarm(const int sig);

#endif