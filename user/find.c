#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"
#include "kernel/fs.h"

// 辅助函数：从路径中提取纯文件名
char *fmtname(char *path)
{
    char *p;
    for (p = path + strlen(path); p >= path && *p != '/'; p--)
        ;
    p++;
    return p;
}

void find(char *path, char *target)
{
    char buf[512];
    int fd;
    struct i_stat
    { // 避免有些老版本 xv6 重名宏冲突
        short type;
        int dev;
        uint ino;
        short nlink;
        uint64 size;
    } st;
    struct dirent de;

    if ((fd = open(path, 0)) < 0)
        return;
    if (fstat(fd, (struct stat *)&st) < 0)
    {
        close(fd);
        return;
    }

    switch (st.type)
    {
    case 1: // T_DIR (目录)
        if (strlen(path) + 1 + DIRSIZ + 1 > sizeof(buf))
            break;
        strcpy(buf, path);
        char *p = buf + strlen(buf);
        *p++ = '/';

        // 循环循环读取目录项
        while (read(fd, &de, sizeof(de)) == sizeof(de))
        {
            if (de.inum == 0)
                continue;
            // 【核心】必须跳过 . 和 .. 否则会陷入无限死递归崩溃
            if (strcmp(de.name, ".") == 0 || strcmp(de.name, "..") == 0)
                continue;

            memmove(p, de.name, DIRSIZ);
            p[DIRSIZ] = 0; // 强制截断字符串

            find(buf, target); // 递归向下查找
        }
        break;

    case 2: // T_FILE (普通文件)
        if (strcmp(fmtname(path), target) == 0)
        {
            printf("%s\n", path);
        }
        break;
    }
    close(fd);
}

int main(int argc, char *argv[])
{
    if (argc < 3)
    {
        fprintf(2, "Usage: find <path> <filename>\n");
        exit(1);
    }
    find(argv[1], argv[2]);
    exit(0);
}
