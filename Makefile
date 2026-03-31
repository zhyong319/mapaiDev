#目标生成目录
DIR_BUILD :=build
#指定源文件目录
DIR_SOURCE :=src
#指定头文件目录
DIR_INC :=inc
#编译标志
CFLAGS :=-O2 -Wall -Wl,-Map=$(DIR_BUILD)/mapai.map
#CFLAGS :=-fsanitize=thread -g -O1 -Wall -Wl,-Map=$(DIR_BUILD)/mapai.map
#需要连接库名称
# CLIBS :=-lpthread -liconv -lmysqlclient -lm
# CLIBS :=-lpthread -lmysqlclient -lm
CLIBS :=-lpthread -lsqlite3 -lm
#查找目录下所有的.C文件
CSOURCE :=$(wildcard src/*.c)
#去掉C文件的路径
CSOURCE :=$(notdir $(CSOURCE))
#替换所有.c文件的后缀为.o
OBJS :=$(CSOURCE:%.c=%.o)
#替换所有.c文件的后缀为.d
DEPS :=$(patsubst %.c,%.d,$(CSOURCE))
#设置目标名
TARGET := $(DIR_BUILD)/mapai.out
#对OBJS变量添加前缀
OBJS:=$(addprefix $(DIR_BUILD)/,$(OBJS))
#对DEPS变量添加前缀
DEPS:=$(addprefix $(DIR_BUILD)/,$(DEPS))
#TARGET:=$(addprefix $(DIR_BUILD)/,$(TARGET))
all: $(TARGET)

ifeq ("$(MAKECMDGOALS)","")
-include $(DEPS)
endif

$(TARGET): $(OBJS)
#	@echo "=> create target => $@"
	gcc -o $@ $(filter %.o,$^) $(CFLAGS) $(CLIBS)


$(DIR_BUILD)/%.d: $(DIR_SOURCE)/%.c | $(DIR_BUILD)
#	@echo "=> create depends file =>$@"
	gcc -MM -I$(DIR_INC) $(filter %.c,$^) | sed "s/\(.*\)\.o/build\/\1.d\ build\/\1.o/g" >$@


$(DIR_BUILD)/%.o: $(DIR_SOURCE)/%.c | $(DIR_BUILD)
#	@echo "=> create compile filei =>$@"
	gcc -o $@ -I$(DIR_INC) -c $(filter %.c,$^) $(CFLAGS) 

$(DIR_BUILD):
	mkdir -p $@

.PHONY:print clean

print:
	@echo $(CSOURCE)
	@echo $(OBJS)
	@echo $(DEPS)

clean:
	@rm -rf $(DIR_BUILD)
	@echo "Target Clean...!"
#	@rm -rf a.out
#	@rm -rf mapai.out
#	@rm -rf mapai.map

install:
	@echo "stop mapai.service"
	@systemctl stop mapai.service
	@echo "compare md5"
	md5sum ./mapai.out /usr/local/mapai/mapai.out
	@echo "copy mapai.out to /usr/local/mapai and update file"
	@rm -rf /usr/local/mapai/mapai.out
	@cp -a ./mapai.out /usr/local/mapai/
	@echo "done!!!"
	@systemctl start mapai.service
	@systemctl status mapai.service
