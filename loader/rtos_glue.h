#ifndef LOADER_RTOS_GLUE_H
#define LOADER_RTOS_GLUE_H

#include "loader_api.h"

#ifdef __cplusplus
extern "C" {
#endif

int  loader_task_create(const char *name,
	void (*entry)(void *),
	void *arg,
	void *stack_buffer,
	uint32_t stack_size_bytes,
	int priority,
	loader_task_t *out_handle);
void loader_task_delete(loader_task_t handle);
void loader_task_yield(void);
void loader_task_delay_ms(uint32_t ms);

int  loader_set_return_command(const char *cmdline);
int  loader_take_return_command(char *buf, int size);

int  loader_start_app_task(void (*entry)(int, char **), int argc, char **argv, uint32_t stack_top);
void loader_wait_app_task(void);
void loader_cleanup_app_tasks(void);

#ifdef __cplusplus
}
#endif

#endif
