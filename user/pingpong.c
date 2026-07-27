#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

int main(int argc, char const *argv[])
{
    int p1[2], p2[2]; // p1: 父->子, p2: 子->父
    pipe(p1);
    pipe(p2);

    char buf[1];
    int pid = fork();

    if (pid < 0)
    {
        fprintf(2, "fork failed\n");
        exit(1);
    }
    else if (pid == 0)
    {                 // 子进程
        close(p1[1]); // 关闭不用的写端
        close(p2[0]); // 关闭不用的读端

        read(p1[0], buf, 1); // 阻塞等待父进程发送
        printf("%d: received ping\n", getpid());

        write(p2[1], "x", 1); // 回复父进程
        close(p1[0]);
        close(p2[1]);
        exit(0);
    }
    else
    { // 父进程
        close(p1[0]);
        close(p2[1]);

        write(p1[1], "ball", 1); // 先行发送一个字节

        read(p2[0], buf, 1); // 阻塞等待子进程回复
        printf("%d: received pong\n", getpid());

        close(p1[1]);
        close(p2[0]);
        exit(0);
    }
}