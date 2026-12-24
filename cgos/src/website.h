/* V1APPS: HOME > SETTINGS: OS 02.20's Website page (website.c) */
#pragma once
#include <stdint.h>

void website_page(void);
/* the calculator's ID as the OS shows it ("00000000" when it has none) */
void website_id(char id[9]);
/* the address in the page's QR code (under 96 characters) */
void website_url(char *out);
uint16_t website_check(char const *s);
/* the code for url: 1 = dark; returns the mask the OS would pick */
int website_qr(char const *url, uint8_t out[49][49]);
