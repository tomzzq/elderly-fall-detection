/** @file debug.c */
#include "debug.h"
#include <stdio.h>

static UART_HandleTypeDef *pUart = NULL;

void Debug_Init(UART_HandleTypeDef *huart)
{
	pUart = huart;
}

/*
 * 重定向 printf 到串口（Keil 需勾选 Options->Target->Use MicroLIB）。
 * 注意：microLib 的 printf 不支持 %f，浮点用 Debug_PrintFloat 打印。
 */
int fputc(int ch, FILE *f)
{
	(void)f;
	if (pUart)
	{
		uint8_t c = (uint8_t)ch;
		HAL_UART_Transmit(pUart, &c, 1, 10);
	}
	return ch;
}

void Debug_PrintFloat(float v, int decimals)
{
	int neg, ip, fp, mult = 1, div;
	int i;

	if (v < 0)
	{
		neg = 1;
		v = -v;
	}
	else
	{
		neg = 0;
	}

	ip = (int)v;
	for (i = 0; i < decimals; i++)
	{
		mult *= 10;
	}
	fp = (int)((v - (float)ip) * (float)mult + 0.5f);
	if (fp >= mult)
	{
		fp = 0;
		ip++;
	}

	if (neg)
	{
		printf("-");
	}
	printf("%d", ip);
	printf(".");

	div = mult / 10;
	while (div > 1 && fp < div)
	{
		printf("0");
		div /= 10;
	}
	printf("%d", fp);
}
