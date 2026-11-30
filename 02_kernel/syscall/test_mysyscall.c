#include <linux/kernel.h>
#include <linux/syscalls.h>
long sys_mysyscall(long val)
{
		printk(KERN_INFO "Welcome to KCCI's embedded system!! app value=%ld\n",val);
		return val*val;
}
