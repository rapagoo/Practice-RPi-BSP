#include <stdio.h>
#include <unistd.h>
#include <stdbool.h>
#include <asm-generic/unistd.h>
#include </home/ubuntu/pi_bsp/kernel/linux/include/uapi/asm-generic/unistd.h>
//#pragma GCC diagnostic ignored "-Wunused-result"
int main()
{
		long key;
		long led;
		long prev;
		printf("input value = ");
		scanf("%lx",&led);
		key = syscall(__NR_mysyscall,led);
		prev = key;
		if(key<0)
		{
				perror("syscall");
				return 1;
		}
		printf("mysyscall return value = %ld\n",key);
		printf("LED TEST START\n");
		while(true)
		{
				key = syscall(__NR_mysyscall, led);
				if(key<0)
				{
						perror("syscall");
						return 1;
				}
				if(prev!=key&&key!=0)
				{
						printf("0:1:2:3:4:5:6:7\n");
						for(int i=0;i<8;++i)
						{
								if((key>>i)&0x1!=0)
								{
										printf("O");
								}
								else
								{
										printf("X");
								}
								if(i<7) printf(":");
						}
						printf("\n\n");
						led = key;
				}
				if((key>>7)&0x1)
				{	
						printf("*LED TEST END(key: %lx)\n", key);
						syscall(__NR_mysyscall, 0);
						break;
				}
				prev = key;
		}
				
		return 0;
}

