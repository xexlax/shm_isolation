savedcmd_test_set_memory.mod := printf '%s\n'   test_set_memory.o | awk '!x[$$0]++ { print("./"$$0) }' > test_set_memory.mod
