
#include "mysqlite3.h"

sqlite3* g_sqlite = NULL;
sqlite3_stmt* g_stmtDelete;
int g_rowCount = 0;
char* g_errMsgPtr = NULL;
const char* dbFileNamePtr = "mapai.sqlite";
const char* createTableStr = "CREATE TABLE IF NOT EXISTS bill (\
sn INTEGER PRIMARY KEY AUTOINCREMENT,\
rxbyte INTEGER NOT NULL,\
id TEXT NOT NULL,\
name TEXT NULL,\
contex TEXT NULL,\
ean13 TEXT NULL,\
quantity INTEGER NOT NULL,\
price REAL NOT NULL,\
subtotal REAL NOT NULL,\
createtime TEXT NOT NULL);";

const char* selectMsgStr = "SELECT * FROM bill;";

// 回调函数：用于处理 SELECT 查询的结果
// 每读取一行数据，该函数会被调用一次
// int SQLite3CallbackGetRow(void *data, int argc, char **argv, char **azColName) 
// {
//     // int i;
//     // fprintf(stderr, "%s: ", (const char*)data);
    
//     // for(i = 0; i < argc; i++) 
//     // {
//     //     printf("%s = %s\n", azColName[i], argv[i] ? argv[i] : "NULL");
//     // }
//     // printf("\n");
//     // g_rowCount = argc;
//     return 1;
// }

// int SQLite3CallbackDeleteRow(void *data, int argc, char **argv, char **azColName)
// {

// }

//OPEN
int SQLite3Open()
{
    int ret = 0;
    ret = sqlite3_open(dbFileNamePtr, &g_sqlite);
    if(ret)
    {
        PrintMesgStr("[ERROR] Open SQLite3 database failed: %s\n", sqlite3_errmsg(g_sqlite));
        return 1;
    }
    PrintMesgStr("[NOTICE] Open SQLite3 database sucess.\n");
    ret = sqlite3_exec(g_sqlite, createTableStr, NULL, 0, &g_errMsgPtr);
    if(ret != SQLITE_OK) 
    {
        PrintMesgStr("[ERROR] SQLite3 has a error: %s\n", g_errMsgPtr);
        sqlite3_free(g_errMsgPtr);
    } else 
    {
        PrintMesgStr("[NOTICE] SQLite3 table was createed.\n");
    }
    return 0;
}

//CLOSE
int SQLite3Close()
{
    sqlite3_close(g_sqlite);
    g_sqlite = NULL;
    return 0;
}