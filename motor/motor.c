#include "motor.h"
#include <driver/gpio.h>
#include "esp_err.h"
#include "freertos/idf_additions.h"
#include "freertos/projdefs.h"
#include "hal/gpio_types.h"
#include "portmacro.h"
#include "sdkconfig.h"
#include <freertos/FreeRTOS.h>
#include "freertos/timers.h"
#include "soc/gpio_num.h"
#include <assert.h>
#include <errno.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <math.h>

typedef struct {
	gpio_num_t pin;
	uint32_t motor_speed_hz;
	SemaphoreHandle_t mutex;
	TaskHandle_t* task;
	uint32_t int_flag; // if truthy, motor will stop, may want to use event handlers l8r
	clock_t start_time;
} motor_dev;

void motor_start(void* const motor_arg) {
	motor_dev* motor = (motor_dev*) motor_arg;

	clock_t time = clock();
	clock_t prev_time = time;
	motor->start_time = time;

	clock_t clock_cycles_hi = 1;
	clock_t clock_cycles_lo = 0;

	float prev_speed = motor->motor_speed_hz;

	while (!motor->int_flag) {
		float motor_speed = motor->motor_speed_hz;

		if (prev_speed != motor_speed) {
			clock_cycles_hi = 0;
			clock_cycles_lo = 1;

			prev_speed = motor_speed;
		}

		time = clock();
		clock_t dt = time - prev_time;
		prev_time = time;

		double total_seconds = (double)(time - motor->start_time) / 1000;
		double cur_hz = ((double) clock_cycles_hi) / clock_cycles_lo;

		if (cur_hz < motor_speed) {
			clock_cycles_hi += dt;
			int rv = gpio_set_level(motor->pin, 1);
		} else {
			clock_cycles_lo += dt;
			int rv = gpio_set_level(motor->pin, 0);
		}
	}

	double total_seconds = (double)(time - motor->start_time) / 1000;
	double hertzage = ((double)clock_cycles_hi / 1000);

	printf("Ran for a total of %f seconds and had a hertzage of %f\n", total_seconds, hertzage);

	// make sure motor is off when thread finishes
	gpio_set_level(motor->pin, 0);
	printf("Ok I\'m done\n");
	vTaskDelete(NULL);
}

motor_handler* init_motor(motor_config* config) {
	motor_dev* motor = malloc(sizeof(motor_dev)); 
	if (!motor) return NULL;

	*motor = (motor_dev){
		.pin = config->pin, // add validation for this later?
		.motor_speed_hz = 0,
		.int_flag = 0,
	};

	gpio_set_direction(config->pin, GPIO_MODE_OUTPUT);

	motor->mutex = xSemaphoreCreateMutex();
	set_motor_speed((motor_handler*) motor, config->motor_speed_hz);

	xTaskCreate(motor_start, config->task_name, 2048, motor, 1, motor->task);

	return (motor_handler*) motor;
}

esp_err_t set_motor_speed(motor_handler* motor, float speed) {
	assert(speed >= 0.0);

	motor_dev* m_motor = (motor_dev*) motor;
	SemaphoreHandle_t mutex = m_motor->mutex;

	xSemaphoreTake(mutex, 0);
	m_motor->motor_speed_hz = speed;
	xSemaphoreGive(mutex);

	return ESP_OK;
}

void destroy_motor(motor_handler* motor) {
	motor_dev* m_motor = (motor_dev*) motor;

	xSemaphoreTake(m_motor->mutex, 0);
	m_motor->int_flag = 1; // thread should stop after this (surely)
	xSemaphoreGive(m_motor->mutex);

	vTaskDelay(100 / portTICK_PERIOD_MS); // horrible ugly hack to prevent use after free
	
	free(motor);
}
