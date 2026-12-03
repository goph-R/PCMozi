/* Links a file into the program as it is: BLOB(name, "path") makes the
 * bytes name[] and their end name_end[]. */
#ifndef BLOB_H
#define BLOB_H

#include <stdint.h>

#ifdef _WIN32
#define BLOB_SECTION ".section .rdata,\"dr\"\n"
#else
#define BLOB_SECTION ".section .rodata\n"
#endif

#define BLOB(name, file)                                \
    __asm__(BLOB_SECTION                                \
            ".global " #name "\n"                       \
            #name ":\n"                                 \
            ".incbin \"" file "\"\n"                    \
            ".global " #name "_end\n"                   \
            #name "_end:\n"                             \
            ".byte 0\n"                                 \
            ".text\n");                                 \
    extern const uint8_t name[], name##_end[]

#endif
