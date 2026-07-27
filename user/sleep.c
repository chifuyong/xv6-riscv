#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h" // 包含 xv6 提供的用户态函数，比如 atoi, sleep, exit

int main(int argc, char const *argv[])
{
    // 1. 检查参数个数。argc 代表参数数量。
    // 如果你在命令行输入 "sleep"，argc 就是 1
    // 如果你输入 "sleep 10"，argv[0]="sleep", argv[1]="10"，argc 就是 2
    if (argc < 2)
    {
        fprintf(2, "错误：请指定暂停的 tick 数！用法: sleep <数字>\n");
        exit(1); // 异常退出
    }

    // 2. 将 argv[1]（字符串 "10"）转化成整数 10
    int ticks = atoi(argv[1]);

    // 3. 调用 xv6 内核提供的 sleep 系统调用
    pause(ticks);
    
    // 4. 必须显式调用 exit 退出进程，否则系统会崩溃！
    exit(0);
}
