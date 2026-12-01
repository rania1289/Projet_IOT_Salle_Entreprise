#include "wokwi-api.h"
#include <stdio.h>
#include <stdlib.h>

typedef struct {
  pin_t pin_out;
  uint32_t presence_attr;
} chip_state_t;

static void chip_timer_event(void *user_data) {
  chip_state_t *chip = (chip_state_t*)user_data;
  uint32_t presence = attr_read(chip->presence_attr);
  
  if (presence == 1) {
    pin_write(chip->pin_out, HIGH);
  } else {
    pin_write(chip->pin_out, LOW);
  }
}

void chip_init() {
  chip_state_t *chip = malloc(sizeof(chip_state_t));
  
  chip->pin_out = pin_init("OUT", OUTPUT_LOW);
  chip->presence_attr = attr_init("presence", 0);

  const timer_config_t timer_config = {
    .callback = chip_timer_event,
    .user_data = chip,
  };
  
  timer_t timer_id = timer_init(&timer_config);
  timer_start(timer_id, 100000, true); // Vérifie l'état toutes les 100 ms
}
