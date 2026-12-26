#ifndef LOADER_CONSOLE_H
#define LOADER_CONSOLE_H

#ifdef __cplusplus
extern "C" {
#endif

void console_putc(int ch);
int  console_getc(void);

#ifdef __cplusplus
}
#endif

#endif
