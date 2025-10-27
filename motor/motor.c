#include "include/motor.h"
#include <driver/gpio.h>
#include "esp_err.h"
#include <assert.h>
#include <pthread.h>
#include <pthread>
#include <stdlib.h>
#include <time.h>

typedef struct {
	int pin;
	float motor_speed;
	pthread_mutex_t* mutex;
	pthread_t* tid;
	int int_flag; // if truthy, motor will stop
} motor_dev;

void* go(void* motor_arg) {
	motor_dev* motor = (motor_dev*) motor_arg;

	clock_t prev_time = clock();
	clock_t clock_cycles_hi = 0;
	clock_t clock_cycles_lo = 1; // set to one to sidestep div by 0
	float prev_speed = motor->motor_speed;

	while (!motor->int_flag) {
		float motor_speed = motor->motor_speed;

		if (prev_speed != motor_speed) {
			clock_cycles_hi = 0;
			clock_cycles_lo = 1;

			prev_speed = motor_speed;
		}

		clock_t now = clock();
		clock_t dt = now - prev_time;

		float ratio = ((float) clock_cycles_hi) / clock_cycles_lo; 
		if (ratio < motor_speed) {
			clock_cycles_hi += dt;
			gpio_set_level(motor->pin, 1);
		} else {
			clock_cycles_lo += dt;
			gpio_set_level(motor->pin, 0);
		}
	}

	// make sure motor is off when thread finishes
	gpio_set_level(motor->pin, 0);
}

motor_handler init_motor(motor_config* config) {
	motor_dev* motor = &(motor_dev){
		.pin = config->pin,
		.motor_speed = config->motor_speed,
		.int_flag = 0,
	};

	pthread_mutex_init(motor->mutex, NULL);
	pthread_create(motor->tid, NULL, go, (void*) motor);

	return (motor_handler*) motor;
}

esp_err_t set_motor_speed(motor_handler motor, float speed) {
	assert(speed >= 0.0);
	assert(speed <= 1.0);

	motor_dev* m_motor = (motor_dev*) motor;
	pthread_mutex_t* mutex = m_motor->mutex;

	pthread_mutex_lock(mutex);
	m_motor->motor_speed = speed;
	pthread_mutex_unlock(mutex);

	return ESP_OK;
}


void destroy_motor(motor_handler* motor) {
	motor_dev* m_motor = (motor_dev*) motor;

	pthread_join(*m_motor->tid, NULL);
	m_motor->int_flag = 1;
	pthread_mutex_destroy(m_motor->mutex);

	free(m_motor);
}
