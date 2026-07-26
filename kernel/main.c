#include "types.h"
#include "param.h"
#include "memlayout.h"
#include "riscv.h"
#include "defs.h"

volatile static int started = 0;

// start() jumps here in supervisor mode on all CPUs.
void
main()
{
  if(cpuid() == 0){
    consoleinit();
    printfinit();
    printf("\n");
    printf("xv6 kernel is booting\n");
    printf("\n");
    // 物理内存分配（4196字节为一块的链表结构）
    kinit();        
    // 创建内核的虚拟内存三级页表
    kvminit();  
    // 将内核根页表的物理地址加载到 RISC-V 的 satp 控制和状态寄存器中，开启硬件分页机制。
    // 让当前的 CPU 核心正式切换并依赖虚拟内存地址访问物理内存（如串口、中断控制器等硬件资源）
    kvminithart();   
    procinit();      // 初始化进程控制块
    trapinit();      // trap vectors
    trapinithart();  // install kernel trap vector
    plicinit();      // set up interrupt controller
    plicinithart();  // ask PLIC for device interrupts
    binit();         // 初始化块缓存（存放最近访问过的磁盘数据块（Block））
    iinit();         // 初始化文件元数据表
    fileinit();      // file table
    virtio_disk_init(); // emulated hard disk
    userinit();      // first user process
    __sync_synchronize();
    started = 1;
  } else {
    while(started == 0)
      ;
    __sync_synchronize();
    printf("hart %d starting\n", cpuid());
    kvminithart();    // turn on paging
    trapinithart();   // install kernel trap vector
    plicinithart();   // ask PLIC for device interrupts
  }

  scheduler();        
}
