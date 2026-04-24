#include "Terminal.h"
#include "Debug_log.h"
#include "app_api.h"
#include <string.h>
#include <cstdlib>

#include "ch32v20x_rcc.h"
#include "ch32v20x_gpio.h"
#include "ch32v20x_usart.h"
#include "ch32v20x_misc.h"

extern void RGB_update();

#ifdef Debug_log_on

static volatile char terminal_rx_buffer[TERMINAL_RX_BUFFER_SIZE];
static volatile int terminal_rx_index = 0;
static volatile bool terminal_line_ready = false;

extern "C" void USART3_IRQHandler(void) __attribute__((interrupt("WCH-Interrupt-fast")));

void USART3_IRQHandler(void)
{
    if (USART_GetITStatus(USART3, USART_IT_RXNE) != RESET)
    {
        uint16_t data = USART_ReceiveData(USART3);
        uint8_t c = data & 0xFF;

        if (terminal_rx_index < TERMINAL_RX_BUFFER_SIZE - 1 && !terminal_line_ready)
        {
            terminal_rx_buffer[terminal_rx_index++] = (char)c;

            if (c == '\n' || c == '\r')
            {
                terminal_rx_buffer[--terminal_rx_index] = '\0';
                terminal_line_ready = true;
            }
        }

        USART_ClearITPendingBit(USART3, USART_IT_RXNE);
    }
}

void Terminal_init()
{
    terminal_rx_index = 0;
    terminal_line_ready = false;
}

void Terminal_process_input()
{
    if (!terminal_line_ready) return ;

    char line[TERMINAL_RX_BUFFER_SIZE] = {0};
    strcpy(line, (char*)terminal_rx_buffer);

    DEBUG("# %s\n", line);

    char *cmd = strtok(line, " ");
    if (!cmd) return ;

    if (strcmp(cmd, "help") == 0 || strcmp(cmd, "h") == 0 || strcmp(cmd, "?") == 0)
    {
        DEBUG("===== BMCU Debug Commands =====\n");
        DEBUG("help/h/?          - Print this help message\n");
        DEBUG("rgb <ch> <idx> <r> <g> <b> - Set RGB LED\n");
        DEBUG("                    ch: 0-3, idx: LED index, r/g/b: 0-255\n");
        DEBUG("                    Example: rgb 0 0 255 0 0 (red on ch0 idx0)\n\n");
        DEBUG("Hint: Input limited to %d characters\n", TERMINAL_RX_BUFFER_SIZE);
    }
    else if (strcmp(cmd, "rgb") == 0)
    {
        char *arg_ch = strtok(NULL, " ");
        char *arg_idx = strtok(NULL, " ");
        char *arg_r = strtok(NULL, " ");
        char *arg_g = strtok(NULL, " ");
        char *arg_b = strtok(NULL, " ");

        if (!arg_ch || !arg_idx || !arg_r || !arg_g || !arg_b)
        {
            DEBUG("Usage: rgb <ch> <idx> <r> <g> <b>\n");
            DEBUG("  ch: LED channel (0-3)\n");
            DEBUG("  idx: LED index\n");
            DEBUG("  r/g/b: color value (0-255)\n\n");
        }
        else
        {
            int ch = atoi(arg_ch);
            int idx = atoi(arg_idx);
            int r = atoi(arg_r);
            int g = atoi(arg_g);
            int b = atoi(arg_b);

            if (ch < 0 || ch > 3)
            {
                DEBUG("Error: channel must be 0-3\n\n");
            }
            else if (r < 0 || r > 255 || g < 0 || g > 255 || b < 0 || b > 255)
            {
                DEBUG("Error: color values must be 0-255\n\n");
            }
            else
            {
                RGBOUT[ch].set_RGB(r, g, b, idx);
                RGB_update();
                DEBUG("Set RGB channel %d index %d to (%d, %d, %d)\n\n", ch, idx, r, g, b);
            }
        }
    }
    else
    {
        DEBUG("Unknown command: %s\n", cmd);
        DEBUG("Type 'help/h/?' for command list\n\n");
    }

    terminal_rx_index = 0;
    terminal_line_ready = false;
}

#endif