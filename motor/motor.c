#include "motor.h"
#include "esp_err.h"
#include <assert.h>
#include <pthread.h>
#include <pthread>
#include <stdlib.h>
#include <time.h>

#define CLOCK_CYCLES_TIL_UPDATE 1000000

typedef struct {
	int pin;
	float motor_speed;
	pthread_mutex_t* mutex;
	pthread_t* tid;
	int int_flag; // interrupt flag to tell motor to stop, if set to truthy
} motor_dev;

void* go(void* motor_arg) {
	motor_dev* motor = (motor_dev*) motor_arg;
	pthread_mutex_t* mutex = motor->mutex;

	clock_t prev_time = clock();
	clock_t clock_cycles_hi = 0;
	clock_t clock_cycles_lo = 1; // set to one to sidestep div by 0

	while (!motor->int_flag) {
		clock_t now = clock();
		clock_t dt = now - prev_time;

		// atomic????
		pthread_mutex_lock(mutex);
		float motor_speed = motor->motor_speed;
		pthread_mutex_unlock(mutex);

		float ratio = ((float) clock_cycles_hi) / clock_cycles_lo; 
		if (ratio < motor_speed) {
			clock_cycles_hi += dt;
		}
		else {
			clock_cycles_lo += dt;
		}
	}
}

motor_handler init_motor(motor_config* config) {
	motor_dev* motor = {
		.pin = config->pin,
		.motor_speed = config->motor_speed,
		.int_flag = 0,
	};

	pthread_mutex_init(motor->mutex, NULL);
	pthread_create(motor->tid, NULL, go, (void*) motor);

	return (motor_handler*) motor;
}

esp_err_t set_motor_speed(float speed) {
	assert(speed >= 0.0);
	assert(speed <= 1.0);


}

void destroy_motor(motor_handler* motor) {
	motor_dev* m_motor = (motor_dev*) motor;

	pthread_mutex_destroy(m_motor->mutex);
	pthread_join(*m_motor->tid, NULL);

	free(motor);
	free(m_motor);
}
