#ifndef __ICONV__H__
#define __ICONV__H__

extern char name_utf8_buff[];
extern char contex_utf8_buff[];
char* gb2312_to_utf8(const char *gb2312_str, char *utf8_buf);

#endif