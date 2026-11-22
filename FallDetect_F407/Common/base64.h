#ifndef __COMMON_BASE64_H
#define __COMMON_BASE64_H

#include <stddef.h>
#include <stdint.h>

/* 输出缓冲区至少需要 4*ceil(input_length/3)+1 字节。 */
size_t Base64_Encode(const uint8_t *input, size_t input_length, char *output);

#endif
