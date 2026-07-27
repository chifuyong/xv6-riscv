#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

// 【替换为这两行】全局关闭对死递归的警告报错
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Winfinite-recursion"

void filter(int listen_fd)
{
    int prime;
    // 从左侧管道读取第一个数，必然是当前流水线已知的最小素数
    if (read(listen_fd, &prime, sizeof(int)) == 0)
    {
        exit(0); // 管道空了，退出
    }
    printf("prime %d\n", prime);

    int p[2];
    pipe(p); // 为下一个子进程创建新管道

    int pid = fork();
    if (pid == 0)
    {
        close(p[1]);  // 新子进程关闭写端
        filter(p[0]); // 递归进入下一层筛选
    }
    else
    {
        close(p[0]); // 当前进程关闭新管道的读端
        int num;
        // 持续读取左侧管道输入的其他数字
        while (read(listen_fd, &num, sizeof(int)) > 0)
        {
            if (num % prime != 0)
            {
                write(p[1], &num, sizeof(int)); // 无法整除，传给右侧子进程
            }
        }
        close(listen_fd);
        close(p[1]);
        wait(0); // 等待右侧子进程完全结束后再退出
        exit(0);
    }
}

// 【新增这一行】恢复默认警告设置
#pragma GCC diagnostic pop

int main()
{
    int p[2];
    pipe(p);
    int pid = fork();

    if (pid == 0)
    {
        close(p[1]);
        filter(p[0]);
    }
    else
    {
        close(p[0]);
        for (int i = 2; i <= 35; i++)
        {
            write(p[1], &i, sizeof(int)); // 主进程生成 2 到 35
        }
        close(p[1]);
        wait(0);
        exit(0);
    }
}
