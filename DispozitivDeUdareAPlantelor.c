#include "pico/stdlib.h"
#include "hardware/i2c.h"
#include "hardware/adc.h"
#include <stdio.h>
#include <string.h>

// ─── Pinout ───────────────────────────────────────────────────────────────────
#define I2C_PORT i2c0
#define SDA_PIN 4
#define SCL_PIN 5
#define LCD_ADDR 0x27

#define BTN_PIN 14	 // GP14 – plant selector button (Pull-up, active LOW)
#define RELAY_PIN 15 // GP15 – relay IN (Active LOW)
#define ADC_GPIO 26	 // GP26 – FC-28 moisture sensor

// ─── LCD helpers ─────────────────────────────────────────────────────────────
#define LCD_BACKLIGHT 0x08
#define ENABLE 0x04

// ─── Sensor calibration ───────────────────────────────────────────────────────
// ADC value when probe is in air (completely dry)
#define ADC_DRY 3000
// ADC value when probe is fully submerged in water
#define ADC_WET 1200

// ─── Pump safety ──────────────────────────────────────────────────────────────
// Maximum time the pump runs per watering cycle (ms)
#define PUMP_MAX_ON_MS 5000
// Cooldown between two watering cycles – per plant profile (ms)
// #define COOLDOWN_CACTUS_MS (30 * 60 * 1000) // 30 min
// #define COOLDOWN_ALOE_MS (15 * 60 * 1000)	// 15 min
#define COOLDOWN_CACTUS_MS (2 * 1000) // 30 min
#define COOLDOWN_ALOE_MS (2 * 1000)	  // 15 min
// #define COOLDOWN_FLORI_MS (1 * 60 * 1000)	//  5 min
#define COOLDOWN_FLORI_MS (2 * 1000)

// ─── Plant profiles ───────────────────────────────────────────────────────────
typedef struct
{
	const char *name;	  
	int threshold;		  
	uint32_t cooldown_ms; 
} PlantProfile;

static const PlantProfile profiles[] = {
	{"Cactus", 25, COOLDOWN_CACTUS_MS},
	{"Aloe", 35, COOLDOWN_ALOE_MS},
	{"Flori", 50, COOLDOWN_FLORI_MS},
};
#define NUM_PROFILES 3

static int current_profile = 0;
static bool pump_running = false;
static uint32_t pump_start_ms = 0;
static uint32_t last_watering_ms = 0; // timestamp of last completed cycle
static int watering_count = 0;		  // total cycles since boot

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

void lcd_cmd(uint8_t cmd) { lcd_send_byte(cmd, 0); }
void lcd_char(char c) { lcd_send_byte(c, 1); }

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

void lcd_string(const char *s)
{
	while (*s)
		lcd_char(*s++);
}

void lcd_print_row(int row, const char *text)
{
	char buf[17];
	snprintf(buf, sizeof(buf), "%-16s", text);
	lcd_set_cursor(row, 0);
	lcd_string(buf);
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

static uint32_t last_btn_time = 0;
static bool last_btn_state = true; // pull-up → idle = true (HIGH)

bool button_pressed()
{
	bool state = gpio_get(BTN_PIN); // true = not pressed (pull-up)
	uint32_t now = to_ms_since_boot(get_absolute_time());

	if (!state && last_btn_state && (now - last_btn_time > 50))
	{
		last_btn_time = now;
		last_btn_state = state;
		return true;
	}
	last_btn_state = state;
	return false;
}

int main()
{
	stdio_init_all();

	// I2C init
	i2c_init(I2C_PORT, 100000);
	gpio_set_function(SDA_PIN, GPIO_FUNC_I2C);
	gpio_set_function(SCL_PIN, GPIO_FUNC_I2C);
	gpio_pull_up(SDA_PIN);
	gpio_pull_up(SCL_PIN);

	sleep_ms(200);
	lcd_init();
	sleep_ms(200);

	// ADC init
	adc_init();
	adc_gpio_init(ADC_GPIO);
	adc_select_input(0);

	// Relay init
	gpio_init(RELAY_PIN);
	gpio_set_dir(RELAY_PIN, GPIO_OUT);
	pump_off();

	// Button init (internal pull-up)
	gpio_init(BTN_PIN);
	gpio_set_dir(BTN_PIN, GPIO_IN);
	gpio_pull_up(BTN_PIN);

	// Welcome screen
	lcd_print_row(0, "Sistem irigare");
	lcd_print_row(1, "Se initializeaza");
	sleep_ms(1500);

	while (1)
	{
		uint32_t now_ms = to_ms_since_boot(get_absolute_time());

		if (button_pressed())
		{
			current_profile = (current_profile + 1) % NUM_PROFILES;

			last_watering_ms = 0;

			// If pump was running, stop it safely
			if (pump_running)
			{
				pump_off();
				pump_running = false;
			}

			// Show profile change confirmation briefly
			char msg[17];
			snprintf(msg, sizeof(msg), "Profil: %s", profiles[current_profile].name);
			lcd_print_row(0, msg);
			lcd_print_row(1, "");
			sleep_ms(800);
		}

		const PlantProfile *p = &profiles[current_profile];

		// ── Safety: auto-stop pump after PUMP_MAX_ON_MS ──────────────────────
		if (pump_running && (now_ms - pump_start_ms >= PUMP_MAX_ON_MS))
		{
			pump_off();
			pump_running = false;
			last_watering_ms = now_ms;
			watering_count++;
		}

		// ── Read sensor ──────────────────────────────────────────────────────
		uint16_t adc_raw = read_moisture_average();
		int umiditate = moisture_percent(adc_raw);

		// ── Watering decision ────────────────────────────────────────────────
		bool cooldown_ok = (last_watering_ms == 0) ||
						   (now_ms - last_watering_ms >= p->cooldown_ms);

		if (!pump_running && umiditate < p->threshold && cooldown_ok)
		{
			pump_on();
			pump_running = true;
			pump_start_ms = now_ms;
		}

		// If soil is now wet enough, stop pump early
		if (pump_running && umiditate >= p->threshold)
		{
			pump_off();
			pump_running = false;
			last_watering_ms = now_ms;
			watering_count++;
		}

		// ── LCD update ───────────────────────────────────────────────────────
		// Row 0: plant type + humidity
		char row0[17];
		snprintf(row0, sizeof(row0), "%s Umid:%d%%", p->name, umiditate);
		lcd_print_row(0, row0);

		// Row 1: status + watering count
		char row1[17];
		if (pump_running)
		{
			snprintf(row1, sizeof(row1), "Udare...  #%d", watering_count + 1);
		}
		else if (!cooldown_ok)
		{
			uint32_t remaining_s = (p->cooldown_ms - (now_ms - last_watering_ms)) / 1000;
			snprintf(row1, sizeof(row1), "Pauza %ds", (int)remaining_s);
		}
		else
		{
			snprintf(row1, sizeof(row1), "Standby   #%d", watering_count);
		}
		lcd_print_row(1, row1);

		sleep_ms(500);
	}
}