#ifndef TERMINAL_H
#define TERMINAL_H

#include <stdint.h>

void Terminal_init();
void Terminal_process_input();

#define TERMINAL_RX_BUFFER_SIZE 32

#endif