#ifndef __MYFILE_H__
#define __MYFILE_H__

struct _filePathStr
{
    char* yanFilePathStr;
    char* telFilePathStr;
};
extern struct _filePathStr filePathStru;
void GetFilePath(int argc, char** argv);
void GetYanInfoObject();
void GetTelInfoObject();

#endif