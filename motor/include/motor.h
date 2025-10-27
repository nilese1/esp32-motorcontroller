#include "esp_err.h"

typedef struct {
  int pin;
  float motor_speed; // always 0 <= x <= 1;
} motor_config;

typedef void *motor_handler;

motor_handler init_motor(motor_config *);

esp_err_t set_motor_speed(motor_handler, float);

void destroy_motor(motor_handler *);
