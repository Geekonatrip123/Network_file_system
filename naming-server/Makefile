all : naming

src = naming.c nm_cl.c nm_ss.c tree.c hashing.c files.c request_handling.c ../common/common.c
headers = nheaders.h

naming: $(src) $(headers)
	gcc -pthread -g -Wall -Wextra $(src) -o naming
