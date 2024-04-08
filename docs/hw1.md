Mathew Joseph

CSE 134

# Hw1 Writeup 

1. The physical address of the first instruction that is executing by BIOS is 0xfff0, which is the address of $eip when starting PintOS. This is because BIOS has 0x00100000 to 0x000F0000 reserved in memory, and the top of that address space is 0xFFF0. So on startup it is always guaranteed that the start of the BIOS program will be at 0xFFF0.
2. A bootloader uses the instructions `mov $0x42 %ah` and `int $0x13` to read from a disk sector. The `int $0x13` is a BIOS interrupt to do a system call and the 13 specifies to do low-level disk operations. The `mov $0x42 %ah` is a specification of what type of operation. 0x42 specifically means that the system call should be an extended read sector. 
3. The bootloader is able to decide if it found a PintOS kernel by reading through a specific memory partition and meeting these qualifications
> It is a used partition `cmpl $0, %es:(%si)`

> It is a PintOS kernel partition `cmpb $0x20, %es:4(%si)`

> It is a bootable partition `cmpb $0x80, %es:(%si)`

If these qualifications are met, then the bootloader knows that it found a PintOS kernel

4. If the bootloader went through all the available hard drives, all their sectors, and all their partitions and wasn't able to find a PintOS kernel, it will jump to the function `no_such_drive`. This function will print `Not found` and call the interrupt `int $0x18` that tells BIOS that the bootstrapping failed and then BIOS will handle the next steps.
5. The command that the bootstrapped calls to transfer control to PintOS is `ljmp *start`. The start register stores the address of the ELF header, which in turn stores the entry point of start() in start.S. 
6. a.  This was the call stack when the function `palloc_get_page()` was called for the first time.
![](call_one.png)
b. The return value of the function was `0x800`
7. a. This was the call stack when `palloc_get_page()` was called for the third time.
![](call_two.png)
b. The return value of the function was `0xc000efbc`