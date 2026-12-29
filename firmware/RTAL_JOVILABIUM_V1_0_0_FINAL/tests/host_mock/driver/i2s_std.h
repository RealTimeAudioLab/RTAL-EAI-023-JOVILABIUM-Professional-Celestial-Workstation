#pragma once
#include <stdbool.h>
#include <stddef.h>
typedef int esp_err_t;typedef void *i2s_chan_handle_t;
#define ESP_OK 0
#define I2S_NUM_0 0
#define I2S_ROLE_MASTER 1
#define I2S_DATA_BIT_WIDTH_32BIT 32
#define I2S_SLOT_MODE_STEREO 2
#define I2S_GPIO_UNUSED -1
typedef struct {int num,role;unsigned dma_desc_num,dma_frame_num;bool auto_clear_after_cb;} i2s_chan_config_t;
typedef struct {unsigned rate;} clk_t;typedef struct {unsigned width,mode;} slot_t;typedef struct {int mclk,bclk,ws,dout,din;} gpio_t;
typedef struct {clk_t clk_cfg;slot_t slot_cfg;gpio_t gpio_cfg;} i2s_std_config_t;
#define I2S_CHANNEL_DEFAULT_CONFIG(n,r) ((i2s_chan_config_t){.num=n,.role=r})
#define I2S_STD_CLK_DEFAULT_CONFIG(r) ((clk_t){.rate=r})
#define I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(w,m) ((slot_t){.width=w,.mode=m})
static inline esp_err_t i2s_new_channel(i2s_chan_config_t*c,i2s_chan_handle_t*t,i2s_chan_handle_t*r){(void)c;(void)r;*t=(void*)1;return 0;}
static inline esp_err_t i2s_channel_init_std_mode(i2s_chan_handle_t t,i2s_std_config_t*c){(void)t;(void)c;return 0;}
static inline esp_err_t i2s_channel_enable(i2s_chan_handle_t t){(void)t;return 0;}
static inline esp_err_t i2s_channel_write(i2s_chan_handle_t t,const void*b,size_t n,size_t*w,unsigned to){(void)t;(void)b;(void)to;*w=n;return 0;}
