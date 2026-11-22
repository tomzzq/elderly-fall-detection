/**
 * @file    base64.c
 * @brief   把 OV2640 输出的 JPEG 二进制转成可放进 OneJSON 字符串的 Base64。
 *
 * 调用者必须保证 output 至少有 4*ceil(input_length/3)+1 字节。
 */
/** @file base64.c */
#include "base64.h"

static const char kTable[] =
	"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

size_t Base64_Encode(const uint8_t *input, size_t input_length, char *output)
{
	size_t in = 0;
	size_t out = 0;

	while (in + 3U <= input_length)
	{
		uint32_t value = ((uint32_t)input[in] << 16) |
		                 ((uint32_t)input[in + 1U] << 8) |
		                 input[in + 2U];
		output[out++] = kTable[(value >> 18) & 0x3FU];
		output[out++] = kTable[(value >> 12) & 0x3FU];
		output[out++] = kTable[(value >> 6) & 0x3FU];
		output[out++] = kTable[value & 0x3FU];
		in += 3U;
	}

	if (in < input_length)
	{
		uint32_t value = (uint32_t)input[in] << 16;
		output[out++] = kTable[(value >> 18) & 0x3FU];
		if (in + 1U < input_length)
		{
			value |= (uint32_t)input[in + 1U] << 8;
			output[out++] = kTable[(value >> 12) & 0x3FU];
			output[out++] = kTable[(value >> 6) & 0x3FU];
			output[out++] = '=';
		}
		else
		{
			output[out++] = kTable[(value >> 12) & 0x3FU];
			output[out++] = '=';
			output[out++] = '=';
		}
	}
	output[out] = '\0';
	return out;
}
