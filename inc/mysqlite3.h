#ifndef __MYSQLITE3__H__
#define __MYSQLITE3__H__

#include <stdio.h>
#include <stdlib.h>
#include <sqlite3.h>
#include <stdint.h>
#include "mythread.h"
extern sqlite3* g_sqlite;
extern int g_rowCount; //多少行计数
extern char* g_errMsgPtr;
int SQLite3Open();
int SQLite3Close();
#endif
