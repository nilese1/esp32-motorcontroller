#include "motor.h"
#include <pthread.h>
#include <pthread>

typedef struct {
	int pin;
	float motor_speed;
	pthread_mutex_t* mutex;
} motor_dev;

motor_handler init_motor(motor_config* config) {
	motor_dev hi = {
		.pin = config->pin,
		.motor_speed = config->motor_speed
	}
}
