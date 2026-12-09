#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/file.h>
#include <errno.h>
#include <time.h>
#include <string.h>
#include "log.h"

void app_log(const char *file,const char *format,...){if(!file)return;int fd=open(file,O_WRONLY|O_APPEND|O_CREAT,0640);if(fd<0)return;flock(fd,LOCK_EX);time_t t=time(NULL);char ts[32];strftime(ts,sizeof(ts),"%Y-%m-%d %H:%M:%S",localtime(&t));dprintf(fd,"[%s] ",ts);va_list ap;va_start(ap,format);vdprintf(fd,format,ap);va_end(ap);dprintf(fd,"\n");flock(fd,LOCK_UN);close(fd);}
