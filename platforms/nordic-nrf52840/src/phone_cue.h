#ifndef ANCHOR_PHONE_CUE_H
#define ANCHOR_PHONE_CUE_H

#include <stdint.h>
#include <stdbool.h>

int phone_cue_advertise(void);
bool phone_take_browse_request(uint8_t request[4]);
#define PHONE_INPUT_EDIT_SIZE 7
bool phone_take_input_edit(uint8_t request[PHONE_INPUT_EDIT_SIZE]);
void phone_cue_poll_advertising(void);
bool phone_monitor_requested(void);
int phone_cue_send(uint8_t id);
void phone_gps_receive(const char* hex);

#endif
