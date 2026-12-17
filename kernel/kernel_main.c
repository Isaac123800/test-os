void kernel_main(void)
{
    volatile unsigned short *video =
        (volatile unsigned short *)0xB8000;

    video[0] = 0x0748; // H
    video[1] = 0x0769; // i
    video[2] = 0x0721; // !

    while (1)
    {
        __asm__ volatile ("hlt");
    }
}
