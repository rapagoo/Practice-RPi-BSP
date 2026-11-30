#include <stdio.h>
#include <unistd.h>
#include <stdlib.h>
#include <asm-generic/unistd.h>
#define __NR_mysyscall 463
//#include "/home/ubuntu/pi_bsp/kernel/linux/include/uapi/asm-generic/unistd.h"
//#pragma GCC diagnostic ignored "-Wunused-result"
int main(int argc, char *argv[])
{
	int i;
	int ledVal=0;
	int keyVal=0;
	int keyValOld=0;

//    printf("input value = ");
//    scanf("%ld",&i);
	if(argc != 2)
	{
		printf("USAGE : %s ledValue[0x00~0xff]\n",argv[0]);
		return 1;
	}
	ledVal = strtol(argv[1],NULL,16);
	if(ledVal<0 || 255 <ledVal)
	{
		printf("USAGE : %s ledValue[0x00~0xff]\n",argv[0]);
		return 2;
	}
	do {

	    keyVal = syscall(__NR_mysyscall,ledVal);
   		if(keyVal<0)
    	{
    		perror("syscall");
       	 	return 1;
    	}
		if(keyVal != keyValOld)
		{
			if(keyVal)
			{
				puts("0:1:2:3:4:5:6:7");
				for(i=0;i<8;i++)
				{
					putchar(keyVal & (0x01 << i) ? 'O' : 'X');

                    if(i < 7 )
                        putchar(':');
                    else
                        putchar('\n');
				}
				putchar('\n');

				ledVal = keyVal;
				if(keyVal == 0x80)
				{
	    			syscall(__NR_mysyscall,ledVal);
					break;
				}
			}
			keyValOld = keyVal;	
		}
	} while(1);
    printf("mysyscall return value = %#04x\n",ledVal);
    return 0;
}
