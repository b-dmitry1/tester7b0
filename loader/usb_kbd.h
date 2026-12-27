#ifndef USB_KBD_H
#define USB_KBD_H

#include <stdint.h>

// USB keyboard/joystick event queue (loader API version 7; joystick events
// are API version 8). usb_hid_on_keyboard() and usb_hid_on_joystick() are
// implemented in usb_kbd.c and fill the queue.
int usb_kbd_read(uint32_t *events, int max_events);
void usb_kbd_clear(void);

// Allow joystick events to be queued. The joystick state is always tracked,
// even while disabled, so enabling does not emit stale transitions.
void usb_joy_set_enabled(int enabled);

#endif
