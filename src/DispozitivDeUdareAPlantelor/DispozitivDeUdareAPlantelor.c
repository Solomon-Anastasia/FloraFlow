#include "pico/stdlib.h"
#include "hardware/i2c.h"
#include "hardware/adc.h"
#include <stdio.h>
#include <string.h>

#define I2C_PORT i2c0
#define SDA_PIN 4
#define SCL_PIN 5
#define LCD_ADDR 0x27

#define RELAY_PIN 15
#define ADC_GPIO 26

#define LCD_BACKLIGHT 0x08
#define ENABLE 0x04

#define ADC_DRY 3000
#define ADC_WET 1200

typedef struct
{
	const char *name;
	int threshold;
	uint32_t cooldown_ms;
} PlantProfile;

static const PlantProfile profiles[] = {
	{"Cactus", 25, (30 * 60 * 1000)},
	{"Aloe", 35, (15 * 60 * 1000)},
	{"Flori", 50, (5 * 1000)},
};

#define NUM_PROFILES 3
static int current_profile = 0;

void lcd_toggle_enable(uint8_t val)
{
	uint8_t d = val | ENABLE;
	i2c_write_blocking(I2C_PORT, LCD_ADDR, &d, 1, false);
	sleep_us(500);
	d = val & ~ENABLE;
	i2c_write_blocking(I2C_PORT, LCD_ADDR, &d, 1, false);
	sleep_us(500);
}

void lcd_send_byte(uint8_t val, int mode)
{
	uint8_t high = mode | (val & 0xF0) | LCD_BACKLIGHT;
	uint8_t low = mode | ((val << 4) & 0xF0) | LCD_BACKLIGHT;
	i2c_write_blocking(I2C_PORT, LCD_ADDR, &high, 1, false);
	lcd_toggle_enable(high);
	i2c_write_blocking(I2C_PORT, LCD_ADDR, &low, 1, false);
	lcd_toggle_enable(low);
}

void lcd_cmd(uint8_t cmd)
{
	lcd_send_byte(cmd, 0);
}

void lcd_char(char c)
{
	lcd_send_byte(c, 1);
}

void lcd_init()
{
	sleep_ms(50);
	lcd_cmd(0x33);
	lcd_cmd(0x32);
	lcd_cmd(0x28);
	lcd_cmd(0x0C);
	lcd_cmd(0x06);
	lcd_cmd(0x01);
	sleep_ms(5);
}

void lcd_set_cursor(int row, int col)
{
	lcd_cmd((row == 0 ? 0x80 : 0xC0) + col);
}

void lcd_print_row(int row, const char *text)
{
	char buf[17];
	snprintf(buf, sizeof(buf), "%-16s", text);
	lcd_set_cursor(row, 0);
	char *s = buf;
	while (*s)
		lcd_char(*s++);
}

void pump_off() { gpio_put(RELAY_PIN, 1); }

uint16_t read_moisture_average()
{
	uint32_t sum = 0;
	for (int i = 0; i < 10; i++)
	{
		sum += adc_read();
		sleep_ms(5);
	}
	return (uint16_t)(sum / 10);
}

int moisture_percent(uint16_t adc_val)
{
	if (adc_val >= ADC_DRY)
		return 0;
	if (adc_val <= ADC_WET)
		return 100;
	return (int)((ADC_DRY - adc_val) * 100 / (ADC_DRY - ADC_WET));
}

int main()
{
	stdio_init_all();
	i2c_init(I2C_PORT, 100000);
	gpio_set_function(SDA_PIN, GPIO_FUNC_I2C);
	gpio_set_function(SCL_PIN, GPIO_FUNC_I2C);
	gpio_pull_up(SDA_PIN);
	gpio_pull_up(SCL_PIN);

	sleep_ms(200);
	lcd_init();

	adc_init();
	adc_gpio_init(ADC_GPIO);
	adc_select_input(0);

	gpio_init(RELAY_PIN);
	gpio_set_dir(RELAY_PIN, GPIO_OUT);
	pump_off();

	lcd_print_row(0, "Sistem irigare");
	lcd_print_row(1, "Se initializeaza");
	sleep_ms(1500);

	while (1)
	{
		uint16_t adc_raw = read_moisture_average();
		int umiditate = moisture_percent(adc_raw);

		char row0[17];
		snprintf(row0, sizeof(row0), "Umiditate: %d%%", umiditate);
		lcd_print_row(0, row0);
		lcd_print_row(1, "Senzor activ");
		sleep_ms(500);

		lcd_print_row(0, "Sistem online");
		lcd_print_row(1, "Standby");
		sleep_ms(1000);
	}
}