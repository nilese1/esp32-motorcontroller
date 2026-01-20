#include "motor.h"
#include <driver/gpio.h>
#include "esp_err.h"
#include "freertos/idf_additions.h"
#include "portmacro.h"
#include "sdkconfig.h"
#include <freertos/FreeRTOS.h>
#include "freertos/timers.h"
#include "soc/gpio_num.h"
#include <assert.h>
#include <errno.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

typedef struct {
	gpio_num_t pin;
	uint32_t motor_speed_hz;
	SemaphoreHandle_t mutex;
	BaseType_t* tid;
	int int_flag; // if truthy, motor will stop
} motor_dev;

void motor_start(void* motor_arg) {
	motor_dev* motor = (motor_dev*) motor_arg;

	clock_t prev_time = clock();
	clock_t clock_cycles_hi = 0;
	clock_t clock_cycles_lo = 1; // set to one to sidestep div by 0
	float prev_speed = motor->motor_speed_hz;

	while (!motor->int_flag) {
		float motor_speed = motor->motor_speed_hz;

		if (prev_speed != motor_speed) {
			clock_cycles_hi = 0;
			clock_cycles_lo = 1;

			prev_speed = motor_speed;
		}

		clock_t now = clock();
		clock_t dt = now - prev_time;
		prev_time = now;

		double ratio = ((double) clock_cycles_hi) / (clock_cycles_lo + clock_cycles_hi); 
		if (ratio < motor_speed) {
			clock_cycles_hi += dt;
			int rv = gpio_set_level(motor->pin, 1);
			printf("I'm high %d\n", rv);
		} else {
			clock_cycles_lo += dt;
			int rv = gpio_set_level(motor->pin, 0);
			printf("I'm low %d\n", rv);
		}
	}

	// make sure motor is off when thread finishes
	gpio_set_level(motor->pin, 0);
}

motor_handler init_motor(motor_config* config) {
	motor_dev* motor = &(motor_dev){
		.pin = config->pin, // add validation for this later?
		.motor_speed_hz = 0,
		.int_flag = 0,
	};

	set_motor_speed((motor_handler*) motor, config->motor_speed);

	motor->mutex = xSemaphoreCreateMutex();
	xTaskCreate(motor_start, "MOTOR", 2048, (void*)motor, 1, NULL);

	return (motor_handler*) motor;
}

esp_err_t set_motor_speed(motor_handler motor, float speed) {
	assert(speed >= 0.0);
	assert(speed <= 1.0);

	motor_dev* m_motor = (motor_dev*) motor;
	SemaphoreHandle_t mutex = m_motor->mutex;

	xSemaphoreTake(mutex);
	m_motor->motor_speed_hz = speed;
	pthread_mutex_unlock(mutex);

	return ESP_OK;
}

void destroy_motor(motor_handler* motor) {
	motor_dev* m_motor = (motor_dev*) motor;

	pthread_join(*m_motor->tid, NULL);
	m_motor->int_flag = 1; // thread should stop after this (surely)
	pthread_mutex_destroy(m_motor->mutex);

	free(m_motor);
}
