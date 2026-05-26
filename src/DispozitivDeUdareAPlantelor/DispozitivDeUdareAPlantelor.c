#include "pico/stdlib.h"
#include "hardware/i2c.h"
#include "hardware/adc.h"
#include <stdio.h>
#include <string.h>
#include <stdint.h>

#define I2C_PORT i2c0
#define SDA_PIN 4
#define SCL_PIN 5
#define LCD_ADDR 0x27

#define BTN_PIN 14
#define RELAY_PIN 15
#define ADC_GPIO 26

#define LCD_BACKLIGHT 0x08
#define ENABLE 0x04

#define ADC_DRY 3000
#define ADC_WET 1200

#define PUMP_MAX_ON_MS 5000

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
static bool pump_running = false;
static uint32_t pump_start_ms = 0;
static uint32_t last_watering_ms = 0;
static int watering_count = 0;
static int moisture_at_pump_start = 0;
static bool water_error = false;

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

void pump_on() { gpio_put(RELAY_PIN, 1); }
void pump_off() { gpio_put(RELAY_PIN, 0); }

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

// Pentru simulare buton - temporar
/*bool button_pressed()
{
	int c = getchar_timeout_us(0);

	if (c == 'b' || c == 'B')
	{
		printf("\nButon apasat din tastatura!\n");
		return true;
	}

	return false;
}*/

bool button_pressed()
{
	static bool last_state = true;

	bool current_state = gpio_get(BTN_PIN);

	if (last_state == true && current_state == false)
	{
		sleep_ms(50); // debounce
		last_state = current_state;
		return true;
	}

	last_state = current_state;
	return false;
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

	gpio_init(BTN_PIN);
	gpio_set_dir(BTN_PIN, GPIO_IN);
	gpio_pull_up(BTN_PIN);

	lcd_print_row(0, "Sistem irigare");
	lcd_print_row(1, "Se initializeaza");
	sleep_ms(1500);

	while (1)
	{
		uint32_t now_ms = to_ms_since_boot(get_absolute_time());

		// Testare temp
		if (button_pressed())
		{
			current_profile = (current_profile + 1) % NUM_PROFILES;
			last_watering_ms = 0;

			if (pump_running)
			{
				pump_off();
				pump_running = false;
			}

			char msg[17];
			snprintf(msg, sizeof(msg), "Profil: %s", profiles[current_profile].name);
			lcd_print_row(0, msg);
			lcd_print_row(1, "");
			sleep_ms(800);
		}

		const PlantProfile *p = &profiles[current_profile];

		// Auto-stop
		if (pump_running && (now_ms - pump_start_ms >= PUMP_MAX_ON_MS))
		{
			pump_off();
			pump_running = false;
			last_watering_ms = now_ms;
			watering_count++;
		}

		uint16_t adc_raw = read_moisture_average();
		int umiditate = moisture_percent(adc_raw);

		// Verificare rezervor gol
		if (pump_running && (now_ms - pump_start_ms >= 3000))
		{
			if (umiditate <= moisture_at_pump_start + 2)
			{
				pump_off();

				pump_running = false;
				water_error = true;

				lcd_print_row(0, "EROARE APA!");
				lcd_print_row(1, "Rezervor gol");

				sleep_ms(2000);
			}
		}

		// Logica de udare
		bool cooldown_ok = (last_watering_ms == 0) || (now_ms - last_watering_ms >= p->cooldown_ms);

		if (!pump_running && umiditate < p->threshold && cooldown_ok)
		{
			pump_on();

			pump_running = true;
			pump_start_ms = now_ms;

			moisture_at_pump_start = umiditate;
			water_error = false;
		}

		if (pump_running && umiditate >= p->threshold)
		{
			pump_off();
			pump_running = false;
			last_watering_ms = now_ms;
			watering_count++;
		}

		// Randare text dinamic
		char row0[17];
		snprintf(row0, sizeof(row0), "%s Umid:%d%%", p->name, umiditate);
		lcd_print_row(0, row0);

		char row1[17];

		if (water_error)
		{
			snprintf(row1, sizeof(row1), "Fara apa!");
		}
		else if (pump_running)
		{
			snprintf(row1, sizeof(row1), "Udare... #%d", watering_count + 1);
		}
		else if (!cooldown_ok)
		{
			uint32_t remaining_s =
				(p->cooldown_ms - (now_ms - last_watering_ms)) / 1000;

			snprintf(row1, sizeof(row1), "Pauza %lus", remaining_s);
		}
		else
		{
			snprintf(row1, sizeof(row1), "Standby #%d", watering_count);
		}

		lcd_print_row(1, row1);

		sleep_ms(500);
	}
}