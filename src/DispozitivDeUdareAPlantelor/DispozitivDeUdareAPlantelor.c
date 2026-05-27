#include "pico/stdlib.h"
#include "hardware/i2c.h"
#include "hardware/adc.h"
#include <stdio.h>
#include <string.h>
#include <stdint.h>

// Configurare hardware I2C si LCD
#define I2C_PORT i2c0
#define SDA_PIN 4
#define SCL_PIN 5
#define LCD_ADDR 0x27

#define BTN_PIN 14
#define RELAY_PIN 15
#define ADC_GPIO 26

// Biti de control pentru LCD prin I2C
#define LCD_BACKLIGHT 0x08
#define ENABLE 0x04

// Calibrare senzor de umiditate
#define ADC_DRY 3000
#define ADC_WET 1200

// Durata max de functionare a pompei intr-o singura sesiune (5 secunde)
// Protectie impotriva functionarii neintrerupte in caz de defect
#define PUMP_MAX_ON_MS 15000
#define NO_WATER_CHECK_DELAY_MS 8000
#define NO_WATER_ADC_DELTA 80

// Profilurile disponibile de plante
typedef struct
{
	const char *name;
	int threshold;
	uint32_t cooldown_ms;
} PlantProfile;

#define NUM_PROFILES 3

// Perioada de cooldown - 30s
static const PlantProfile profiles[] =
	{
		{"Cactus", 25, (10 * 1000)},
		{"Aloe", 35, (10 * 1000)},
		{"Flori", 50, (10 * 1000)},
};

// Variabile globale de stare
static int current_profile = 0;
static int watering_count = 0;
// static int moisture_at_pump_start = 0;
static int no_water_checks = 0;

static uint32_t pump_start_ms = 0;
static uint32_t last_watering_ms = 0;
static uint16_t adc_at_pump_start = 0;

static bool pump_running = false;
static bool water_error = false;

// Trimitere impuls pe pinul enable al LCD-ului pentru a valida datele
void lcd_toggle_enable(uint8_t val)
{
	uint8_t d = val | ENABLE;

	i2c_write_blocking(I2C_PORT, LCD_ADDR, &d, 1, false);
	sleep_us(500);

	d = val & ~ENABLE;

	i2c_write_blocking(I2C_PORT, LCD_ADDR, &d, 1, false);
	sleep_us(500);
}

// Trimitere byte complet catre LCD in doua transe
// mode = 0 pentru comanda, mode = 1 pentru caracter (date)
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

// Initializeaza LCD-ul in modul 4-bit conform secventei din datasheet
void lcd_init()
{
	sleep_ms(50);

	lcd_cmd(0x33); // Secventa de initializare
	lcd_cmd(0x32); // Trecere in modul 4-bit
	lcd_cmd(0x28); // Modul 4-bit, 2 linii, caractere 5x8 puncte
	lcd_cmd(0x0C); // Display ON, cursor OFF, fara blink
	lcd_cmd(0x06); // Incrementare automata a cursorului la dreapta
	lcd_cmd(0x01); // Sterge tot ecranul si muta cursorul la inceput

	sleep_ms(5);
}

void lcd_set_cursor(int row, int col)
{
	// Adresa DDRAM: 0x80 - linia 1, 0xC0 - linia 2
	lcd_cmd((row == 0 ? 0x80 : 0xC0) + col);
}

void lcd_print_row(int row, const char *text)
{
	char buf[17];

	// Aliniere la stanga, completare cu spatii
	snprintf(buf, sizeof(buf), "%-16s", text);
	lcd_set_cursor(row, 0);

	char *s = buf;
	while (*s)
	{
		lcd_char(*s++);
	}
}

void pump_on() { gpio_put(RELAY_PIN, 1); }
void pump_off() { gpio_put(RELAY_PIN, 0); }

// Citire medie a 10 valori ADC pentru a reduce zgomotul electric.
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

// Convertire valoare ADC bruta intr-un procent de umiditate (0-100%)
int moisture_percent(uint16_t adc_val)
{
	if (adc_val >= ADC_DRY)
		return 0;

	if (adc_val <= ADC_WET)
		return 100;

	return (int)((ADC_DRY - adc_val) * 100 / (ADC_DRY - ADC_WET));
}

bool button_pressed()
{
	static bool last_state = true;
	bool current_state = gpio_get(BTN_PIN);

	// Detectam frontul descendent
	if (last_state == true && current_state == false)
	{
		sleep_ms(50); // Debounce
		last_state = current_state;

		return true;
	}

	last_state = current_state;

	return false;
}

int main()
{
	// Initializare USB/UART pentru debug
	stdio_init_all();

	// Configurare I2C la 100 kHz pentru comunicatia cu LCD-u
	i2c_init(I2C_PORT, 100000);
	gpio_set_function(SDA_PIN, GPIO_FUNC_I2C);
	gpio_set_function(SCL_PIN, GPIO_FUNC_I2C);
	gpio_pull_up(SDA_PIN);
	gpio_pull_up(SCL_PIN);

	// Pauza pentru stabilizarea LCD-ului dupa aplicarea tensiu
	sleep_ms(200);
	// Initializare LCD-ul in modul 4-bit
	lcd_init();

	// Initializare convertorul analogic-digital (ADC)
	adc_init();
	adc_gpio_init(ADC_GPIO);
	adc_select_input(0);

	// Configurara pin mofset ca iesire digitala
	gpio_init(RELAY_PIN);
	gpio_set_dir(RELAY_PIN, GPIO_OUT);
	pump_off();

	// Configurare pin buton ca intrare cu pull-up intern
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
			// Round-robin pentru profil
			current_profile = (current_profile + 1) % NUM_PROFILES;
			last_watering_ms = 0;
			water_error = false;
			no_water_checks = 0;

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

		// Auto-stop dupa durata maxima permisa
		if (pump_running && (now_ms - pump_start_ms >= PUMP_MAX_ON_MS))
		{
			pump_off();

			pump_running = false;
			last_watering_ms = now_ms;
			watering_count++;
		}

		// Citire umiditate
		uint16_t adc_raw = read_moisture_average();
		int umiditate = moisture_percent(adc_raw);

		// Verificare rezervor gol
		if (pump_running &&
			(now_ms - pump_start_ms >= 10000) &&
			umiditate < p->threshold)
		{
			pump_off();

			pump_running = false;
			water_error = true;
			last_watering_ms = now_ms;

			lcd_print_row(0, "EROARE APA!");
			lcd_print_row(1, "Rezervor gol");

			sleep_ms(2000);
		}

		// Conditii pentru a porni udarea
		bool cooldown_ok = (last_watering_ms == 0) || (now_ms - last_watering_ms >= p->cooldown_ms);

		if (!pump_running && umiditate < p->threshold && cooldown_ok)
		{
			no_water_checks = 0;
			pump_on();

			pump_running = true;
			pump_start_ms = now_ms;

			adc_at_pump_start = adc_raw;
			water_error = false;
		}

		// Oprire pompa cand s-a atins pragul de umiditate
		if (pump_running && umiditate >= p->threshold)
		{
			pump_off();

			pump_running = false;

			last_watering_ms = now_ms;
			watering_count++;
		}

		// Linia superioara: profil + umiditate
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
			uint32_t remaining_s = (p->cooldown_ms - (now_ms - last_watering_ms)) / 1000;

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