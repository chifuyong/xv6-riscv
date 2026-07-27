#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"
#include "kernel/param.h"

int main(int argc, char *argv[])
{
    if (argc < 2)
    {
        fprintf(2, "Usage: xargs <command> [args...]\n");
        exit(1);
    }

    char *exec_argv[MAXARG];
    // 1. 把 xargs 后面的固定指令参数拷贝过去 (例如 xargs echo -> 拷贝 echo)
    for (int i = 1; i < argc; i++)
    {
        exec_argv[i - 1] = argv[i];
    }

    char buf[1024];
    int n;
    int arg_index = argc - 1; // 待拼接输入参数的起始下标
    int buf_ptr = 0;

    // 2. 从标准输入 (0) 逐个字符读取
    while ((n = read(0, &buf[buf_ptr], 1)) > 0)
    {
        // 如果遇到换行符，说明读完了一行，需要执行一次命令
        if (buf[buf_ptr] == '\n')
        {
            buf[buf_ptr] = '\0';          // 字符串结尾
            exec_argv[arg_index] = buf;   // 作为最后一个参数
            exec_argv[arg_index + 1] = 0; // exec 的参数数组必须以 0 结尾

            if (fork() == 0)
            {
                exec(exec_argv[0], exec_argv);
                fprintf(2, "exec failed\n");
                exit(1);
            }
            else
            {
                wait(0);     // 父进程等待本次子进程执行完
                buf_ptr = 0; // 重置缓冲区指针，处理下一行
            }
        }
        else
        {
            buf_ptr++;
        }
    }
    exit(0);
}
