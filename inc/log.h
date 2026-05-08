#ifndef __LOG__H__
#define __LOG__H__

#include <stdio.h>
#include <string.h>
#include <sys/time.h>
#include <time.h>

int OpenLogFile();
int CloseLogFile();
void WriteMessage2Errorlog(const char* errStr);


#endif