#include "Terminal.h"
#include "Debug_log.h"
#include "app_api.h"
#include "many_soft_AS5600.h"
#include "hal/time_hw.h"
#include <string.h>
#include <cstdlib>

#include "ch32v20x_rcc.h"
#include "ch32v20x_gpio.h"
#include "ch32v20x_usart.h"
#include "ch32v20x_misc.h"

extern void RGB_update();
extern AS5600_soft_IIC_many MC_AS5600;
extern void Motion_control_set_PWM(uint8_t CHx, int PWM);
extern void ADC_DMA_poll(void);
extern const float* ADC_DMA_get_value(void);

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
        DEBUG("                    Example: rgb 0 0 255 0 0 (red on ch0 idx0)\n");
        DEBUG("angle <ch>        - Get angle every second for 30 seconds\n");
        DEBUG("                    ch: 0-3\n");
        DEBUG("                    Angle range: 0-4095 (12-bit, 0-360°)\n");
        DEBUG("                    Example: angle 0 (get angle for channel 0)\n");
        DEBUG("angles <sec>     - Get angles for all channels as fast as possible\n");
        DEBUG("                    sec: duration in seconds\n");
        DEBUG("                    Format: ch0 ch1 ch2 ch3\n");
        DEBUG("                    Offline channels show 0\n");
        DEBUG("                    Example: angles 5 (output for 5 seconds)\n");
        DEBUG("motor <ch> <pwm>   - Control motor rotation\n");
        DEBUG("                    ch: 0-3\n");
        DEBUG("                    pwm: -1000 to 1000\n");
        DEBUG("                    Positive: forward, Negative: reverse, 0: stop\n");
        DEBUG("                    Example: motor 0 500 (forward)\n");
        DEBUG("pull <ch>        - Get pull ADC every second for 30 seconds\n");
        DEBUG("                    ch: 0-3\n");
        DEBUG("                    Output: voltage in V\n");
        DEBUG("                    Range: 1.0-2.0V typical, calibrated to 1.65V center\n");
        DEBUG("                    Example: pull 0\n");
        DEBUG("pulls <sec>      - Get pull ADC for all channels as fast as possible\n");
        DEBUG("                    sec: duration in seconds\n");
        DEBUG("                    Format: ch0 ch1 ch2 ch3\n");
        DEBUG("                    Example: pulls 5 (output for 5 seconds)\n");
        DEBUG("online <ch>       - Get online ADC every second for 30 seconds\n");
        DEBUG("                    ch: 0-3\n");
        DEBUG("                    Output: voltage in V\n");
        DEBUG("                    Range: <0.30V offline, 0.30-3.00V inserted, >1.7V with filament\n");
        DEBUG("                    Example: online 0\n");
        DEBUG("onlines <sec>     - Get online ADC for all channels as fast as possible\n");
        DEBUG("                    sec: duration in seconds\n");
        DEBUG("                    Format: ch0 ch1 ch2 ch3\n");
        DEBUG("                    Example: onlines 5 (output for 5 seconds)\n\n");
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
    else if (strcmp(cmd, "angle") == 0)
    {
        char *arg_ch = strtok(NULL, " ");
        
        if (!arg_ch)
        {
            DEBUG("Usage: angle <ch>\n");
            DEBUG("  ch: channel (0-3)\n\n");
        }
        else
        {
            int ch = atoi(arg_ch);
            if (ch < 0 || ch > 3)
            {
                DEBUG("Error: channel must be 0-3\n\n");
            }
            else
            {
                DEBUG("Getting angle for channel %d every second for 30 seconds...\n\n", ch);
                for (int i = 0; i < 30; i++)
                {
                    MC_AS5600.updata_angle();
                    if (MC_AS5600.online[ch])
                    {
                        int16_t angle = MC_AS5600.raw_angle[ch];
                        const char *magnet_status = "unknown";
                        if (MC_AS5600.magnet_stu[ch] == AS5600_soft_IIC_many::offline) magnet_status = "offline";
                        else if (MC_AS5600.magnet_stu[ch] == AS5600_soft_IIC_many::low) magnet_status = "low";
                        else if (MC_AS5600.magnet_stu[ch] == AS5600_soft_IIC_many::normal) magnet_status = "normal";
                        else if (MC_AS5600.magnet_stu[ch] == AS5600_soft_IIC_many::high) magnet_status = "high";
                        DEBUG("[%d/30] Channel %d: Angle = %d, Magnet = %s\n", i+1, ch, angle, magnet_status);
                    }
                    else
                    {
                        DEBUG("[%d/30] Channel %d: AS5600 offline\n", i+1, ch);
                    }
                    delay(1000);
                }
                DEBUG("\nAngle measurement completed\n\n");
            }
        }
    }
    else if (strcmp(cmd, "angles") == 0)
    {
        char *arg_sec = strtok(NULL, " ");
        if (!arg_sec)
        {
            DEBUG("Usage: angles <sec>\n");
            DEBUG("  sec: duration in seconds\n\n");
        }
        else
        {
            int sec = atoi(arg_sec);
            if (sec <= 0)
            {
                DEBUG("Error: seconds must be positive\n\n");
            }
            else
            {
                DEBUG("Getting angles for all channels as fast as possible for %d seconds...\n\n", sec);
                const uint32_t start_time = time_ticks32();
                int count = 0;
                
                while ((uint32_t)(time_ticks32() - start_time) < ms_to_ticks32(sec * 1000u))
                {
                    MC_AS5600.updata_angle();
                    int angles[4] = {0, 0, 0, 0};
                    
                    for (int i = 0; i < 4; i++)
                    {
                        if (MC_AS5600.online[i])
                        {
                            angles[i] = MC_AS5600.raw_angle[i];
                        }
                        else
                        {
                            angles[i] = 0;
                        }
                    }
                    
                    DEBUG("%d %d %d %d\n", angles[0], angles[1], angles[2], angles[3]);
                    count++;
                }
                
                DEBUG("\nFast mode completed. Total readings: %d\n\n", count);
            }
        }
    }
    else if (strcmp(cmd, "motor") == 0)
    {
        char *arg_ch = strtok(NULL, " ");
        char *arg_pwm = strtok(NULL, " ");
        
        if (!arg_ch || !arg_pwm)
        {
            DEBUG("Usage: motor <ch> <pwm>\n");
            DEBUG("  ch: 0-3\n");
            DEBUG("  pwm: -1000 to 1000\n");
            DEBUG("  Positive: forward, Negative: reverse, 0: stop\n\n");
        }
        else
        {
            int ch = atoi(arg_ch);
            int pwm = atoi(arg_pwm);
            
            if (ch < 0 || ch > 3)
            {
                DEBUG("Error: channel must be 0-3\n\n");
            }
            else if (pwm < -1000 || pwm > 1000)
            {
                DEBUG("Error: pwm must be between -1000 and 1000\n\n");
            }
            else
            {
                Motion_control_set_PWM(ch, pwm);
                DEBUG("Set motor channel %d to PWM: %d\n\n", ch, pwm);
            }
        }
    }
    else if (strcmp(cmd, "pull") == 0)
    {
        char *arg_ch = strtok(NULL, " ");
        
        if (!arg_ch)
        {
            DEBUG("Usage: pull <ch>\n");
            DEBUG("  ch: 0-3\n\n");
        }
        else
        {
            int ch = atoi(arg_ch);
            if (ch < 0 || ch > 3)
            {
                DEBUG("Error: channel must be 0-3\n\n");
            }
            else
            {
                DEBUG("Getting pull ADC for channel %d every second for 30 seconds...\n\n", ch);
                for (int i = 0; i < 30; i++)
                {
                    ADC_DMA_poll();
                    const float *v = ADC_DMA_get_value();
                    float pull_voltage = 0.0f;
                    switch (ch)
                    {
                    case 0: pull_voltage = v[6]; break;
                    case 1: pull_voltage = v[4]; break;
                    case 2: pull_voltage = v[2]; break;
                    case 3: pull_voltage = v[0]; break;
                    }
                    DEBUG("[%d/30] Channel %d: ", i+1, ch);
                    int raw_value = (int)(pull_voltage * 8190.0f / 3.3f);
                    DEBUG("%d", raw_value);
                    DEBUG(" (");
                    DEBUG_float(pull_voltage);
                    DEBUG(") V\n");
                    delay(1000);
                }
                DEBUG("\nPull ADC measurement completed\n\n");
            }
        }
    }
    else if (strcmp(cmd, "pulls") == 0)
    {
        char *arg_sec = strtok(NULL, " ");
        if (!arg_sec)
        {
            DEBUG("Usage: pulls <sec>\n");
            DEBUG("  sec: duration in seconds\n\n");
        }
        else
        {
            int sec = atoi(arg_sec);
            if (sec <= 0)
            {
                DEBUG("Error: seconds must be positive\n\n");
            }
            else
            {
                DEBUG("Getting pull ADC for all channels as fast as possible for %d seconds...\n\n", sec);
                const uint32_t start_time = time_ticks32();
                int count = 0;
                
                while ((uint32_t)(time_ticks32() - start_time) < ms_to_ticks32(sec * 1000u))
                {
                    ADC_DMA_poll();
                    const float *v = ADC_DMA_get_value();
                    int raw0 = (int)(v[6] * 8190.0f / 3.3f);
                    int raw1 = (int)(v[4] * 8190.0f / 3.3f);
                    int raw2 = (int)(v[2] * 8190.0f / 3.3f);
                    int raw3 = (int)(v[0] * 8190.0f / 3.3f);
                    DEBUG("%d", raw0);
                    DEBUG(" (");
                    DEBUG_float(v[6]);
                    DEBUG(") ");
                    DEBUG("%d", raw1);
                    DEBUG(" (");
                    DEBUG_float(v[4]);
                    DEBUG(") ");
                    DEBUG("%d", raw2);
                    DEBUG(" (");
                    DEBUG_float(v[2]);
                    DEBUG(") ");
                    DEBUG("%d", raw3);
                    DEBUG(" (");
                    DEBUG_float(v[0]);
                    DEBUG(")");
                    DEBUG("\n");
                    count++;
                }
                
                DEBUG("\nCompleted. Total readings: %d\n\n", count);
            }
        }
    }
    else if (strcmp(cmd, "online") == 0)
    {
        char *arg_ch = strtok(NULL, " ");
        
        if (!arg_ch)
        {
            DEBUG("Usage: online <ch>\n");
            DEBUG("  ch: 0-3\n\n");
        }
        else
        {
            int ch = atoi(arg_ch);
            if (ch < 0 || ch > 3)
            {
                DEBUG("Error: channel must be 0-3\n\n");
            }
            else
            {
                DEBUG("Getting online ADC for channel %d every second for 30 seconds...\n\n", ch);
                for (int i = 0; i < 30; i++)
                {
                    ADC_DMA_poll();
                    const float *v = ADC_DMA_get_value();
                    float online_voltage = 0.0f;
                    switch (ch)
                    {
                    case 0: online_voltage = v[7]; break;
                    case 1: online_voltage = v[5]; break;
                    case 2: online_voltage = v[3]; break;
                    case 3: online_voltage = v[1]; break;
                    }
                    DEBUG("[%d/30] Channel %d: ", i+1, ch);
                    int raw_value = (int)(online_voltage * 8190.0f / 3.3f);
                    DEBUG("%d", raw_value);
                    DEBUG(" (");
                    DEBUG_float(online_voltage);
                    DEBUG(") V\n");
                    delay(1000);
                }
                DEBUG("\nOnline ADC measurement completed\n\n");
            }
        }
    }
    else if (strcmp(cmd, "onlines") == 0)
    {
        char *arg_sec = strtok(NULL, " ");
        if (!arg_sec)
        {
            DEBUG("Usage: onlines <sec>\n");
            DEBUG("  sec: duration in seconds\n\n");
        }
        else
        {
            int sec = atoi(arg_sec);
            if (sec <= 0)
            {
                DEBUG("Error: seconds must be positive\n\n");
            }
            else
            {
                DEBUG("Getting online ADC for all channels as fast as possible for %d seconds...\n\n", sec);
                const uint32_t start_time = time_ticks32();
                int count = 0;
                
                while ((uint32_t)(time_ticks32() - start_time) < ms_to_ticks32(sec * 1000u))
                {
                    ADC_DMA_poll();
                    const float *v = ADC_DMA_get_value();
                    int raw0 = (int)(v[7] * 8190.0f / 3.3f);
                    int raw1 = (int)(v[5] * 8190.0f / 3.3f);
                    int raw2 = (int)(v[3] * 8190.0f / 3.3f);
                    int raw3 = (int)(v[1] * 8190.0f / 3.3f);
                    DEBUG("%d", raw0);
                    DEBUG(" (");
                    DEBUG_float(v[7]);
                    DEBUG(") ");
                    DEBUG("%d", raw1);
                    DEBUG(" (");
                    DEBUG_float(v[5]);
                    DEBUG(") ");
                    DEBUG("%d", raw2);
                    DEBUG(" (");
                    DEBUG_float(v[3]);
                    DEBUG(") ");
                    DEBUG("%d", raw3);
                    DEBUG(" (");
                    DEBUG_float(v[1]);
                    DEBUG(")");
                    DEBUG("\n");
                    count++;
                }
                
                DEBUG("\nCompleted. Total readings: %d\n\n", count);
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