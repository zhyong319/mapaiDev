#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <iconv.h>
#include <errno.h>

#define UTF8_BUFF_MAX 50

char name_utf8_buff[UTF8_BUFF_MAX] = {0}; //定义一个转换UTF8后的缓冲区
char contex_utf8_buff[UTF8_BUFF_MAX] = {0}; //定义一个转换UTF8后的缓冲区
/**
 * GB2312 转 UTF-8
 * @param gb2312_str  输入的 GB2312 编码字符串（以 '\0' 结尾）
 * @param utf8_buf    输出的 UTF-8 缓冲区
 * @param buf_size    输出缓冲区大小（建议至少为输入长度的 2 倍）
 * @return 成功返回转换后的UTF-8缓冲区指针
 */
char* gb2312_to_utf8(const char *gb2312_str, char *utf8_buf) 
{
    size_t buf_size = UTF8_BUFF_MAX;
    memset(utf8_buf, 0, UTF8_BUFF_MAX);
    if (gb2312_str == NULL) 
    {
        strcpy(utf8_buf, "\0");
        return utf8_buf;
    }

    // 初始化 iconv 转换描述符（输入编码 GB2312，输出编码 UTF-8）
    // 注意：部分系统可能需要用 "GBK" 替代 "GB2312"（GBK 兼容 GB2312）
    iconv_t cd = iconv_open("UTF-8", "GB2312");
    if (cd == (iconv_t)-1) 
    {
        //fprintf(stderr, "iconv_open 失败：不支持的编码（可能需要替换为 GBK）\n");
        strcpy(utf8_buf, "[ERROR] iconv_open 失败：不支持的编码(可能需要替换为 GBK)\n");
        return utf8_buf;
    }

    // 计算输入长度（不含 '\0'）
    size_t in_len = strlen(gb2312_str);
    // 输入缓冲区指针（iconv 会修改指针，需用临时变量）
    char *in_buf = (char *)gb2312_str;
    // 输出缓冲区指针和剩余大小
    char *out_buf = utf8_buf;
    size_t out_len = buf_size - 1;  // 预留一个字节给 '\0'

    // 执行转换
    size_t ret = iconv(cd, &in_buf, &in_len, &out_buf, &out_len);
    if (ret == (size_t)-1) 
    {
        fprintf(stderr, "转换失败：");
        switch (errno) 
        {
            case EILSEQ:  strcpy(utf8_buf, "无效的GB2312字节\n"); break;
            case EINVAL:  strcpy(utf8_buf, "编码不完整\n"); break;
            case E2BIG:   strcpy(utf8_buf, "输出缓冲区空间不足\n"); break;
            default:      strcpy(utf8_buf, "未知错误\n");break;
        }
        iconv_close(cd);
        return utf8_buf;
    }

    // 添加字符串结束符
    *out_buf = '\0';
    // 关闭转换描述符
    iconv_close(cd);
    return utf8_buf;
}

// // 测试示例
// int main() 
// {
    

//     // 测试 2：混合 ASCII 和 GB2312 字符（假设源码以 GB2312 编码保存）
//     // 注意：若源码保存为 UTF-8，此字符串需手动改为 GB2312 字节流
//     const char gb_str2[] = {0x47 ,0x42 ,0x32 ,0x33 ,0x31 ,0x32 ,0xd7 ,0xaa ,0x55 ,0x54 ,0x46 ,0x38 ,0xbb ,0xec ,0xba ,0xcf ,0xc4 ,0xa3 ,0xca ,0xbd ,0xb2 ,0xe2 ,0xca ,0xd4 ,0x0a, '\0'};  // 假设为 GB2312 编码
//     char utf8_buf2[100] = {0};
//     PrintMesgStr("转换后的结果：%s\n", gb2312_to_utf8(gb_str2, utf8_buf2, sizeof(utf8_buf2)));
//     // int len2 = gb2312_to_utf8(gb_str2, utf8_buf2, sizeof(utf8_buf2));
//     // if (len2 > 0) {
//     //     PrintMesgStr("测试 2 转换结果：%s（字节数：%d）\n", utf8_buf2, len2);
//     // } else {
//     //     PrintMesgStr("测试 2 转换失败\n");
//     // }

//     return 0;
// }
