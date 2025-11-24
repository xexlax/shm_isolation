savedcmd_shm_isolation.o := ld -m elf_x86_64 -z noexecstack --no-warn-rwx-segments   -r -o shm_isolation.o @shm_isolation.mod 
