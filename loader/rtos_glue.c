#include <string.h>
#include "FreeRTOS.h"
#include "task.h"
#include "loader_api.h"
#include "rtos_glue.h"
// Idle task static memory
static StaticTask_t idle_tcb;
static StackType_t  idle_stack[configMINIMAL_STACK_SIZE];
// Application main task
static StaticTask_t app_main_tcb;
static TaskHandle_t app_main_handle;
static TaskHandle_t loader_cli_handle;
// Up to 3 application-created tasks (TCBs owned by loader, stacks by app)
static StaticTask_t app_task_tcb[LOADER_MAX_TASKS];
static TaskHandle_t app_task_handle[LOADER_MAX_TASKS];
static uint8_t app_task_used[LOADER_MAX_TASKS];

static struct
{
	void (*entry)(int, char **);
	int argc;
	char **argv;
} app_args;
// Return command buffer
static char return_cmd[LOADER_COMMAND_MAX + 1];
static int return_cmd_set = 0;

static void loader_app_task(void *arg)
{
	(void)arg;

	app_args.entry(app_args.argc, app_args.argv);

	// Notify the CLI task and delete ourselves. The CLI task has lower
	// priority, so deletion completes before it wakes up.
	xTaskNotifyGive(loader_cli_handle);
	vTaskDelete(NULL);
}

int loader_start_app_task(void (*entry)(int, char **), int argc, char **argv, uint32_t stack_top)
{
	uint32_t stack_base;

	if (!entry)
		return -1;

	if (stack_top < APP_RAM_BASE + APP_MAIN_STACK_SIZE || stack_top > APP_RAM_END)
		return -1;

	stack_base = stack_top - APP_MAIN_STACK_SIZE;
	if (stack_base & 7U)
		return -1;

	app_args.entry = entry;
	app_args.argc = argc;
	app_args.argv = argv;

	loader_cli_handle = xTaskGetCurrentTaskHandle();

	app_main_handle = xTaskCreateStatic(loader_app_task,
		"app",
		APP_MAIN_STACK_SIZE / sizeof(StackType_t),
		NULL,
		tskIDLE_PRIORITY + 2,
		(StackType_t *)(uintptr_t)stack_base,
		&app_main_tcb);
	return app_main_handle ? 0 : -1;
}

void loader_wait_app_task(void)
{
	ulTaskNotifyTake(pdTRUE, portMAX_DELAY);

	// Give the idle task a tick to release the self-deleted static TCB.
	vTaskDelay(1);
}

void loader_cleanup_app_tasks(void)
{
	int i;
	int deleted = 0;

	for (i = 0; i < LOADER_MAX_TASKS; i++)
	{
		if (app_task_used[i] && app_task_handle[i])
		{
			if (app_task_handle[i] != xTaskGetCurrentTaskHandle())
			{
				vTaskDelete(app_task_handle[i]);
				deleted = 1;
			}
			app_task_handle[i] = NULL;
			app_task_used[i] = 0;
		}
	}

	if (deleted)
		vTaskDelay(1);
}

int loader_task_create(const char *name,
	void (*entry)(void *),
	void *arg,
	void *stack_buffer,
	uint32_t stack_size_bytes,
	int priority,
	loader_task_t *out_handle)
{
	int i;
	TaskHandle_t handle;

	if (!entry || !stack_buffer)
		return -1;
	if (((uintptr_t)stack_buffer & 7U) != 0)
		return -1;
	if (stack_size_bytes < (uint32_t)(configMINIMAL_STACK_SIZE * sizeof(StackType_t)))
		return -1;
	if (priority < 1 || priority >= configMAX_PRIORITIES)
		return -1;

	for (i = 0; i < LOADER_MAX_TASKS; i++)
	{
		if (!app_task_used[i])
			break;
	}
	if (i >= LOADER_MAX_TASKS)
		return -1;

	handle = xTaskCreateStatic(entry,
		name ? name : "task",
		stack_size_bytes / sizeof(StackType_t),
		arg,
		(UBaseType_t)priority,
		(StackType_t *)stack_buffer,
		&app_task_tcb[i]);
	if (!handle)
		return -1;

	app_task_handle[i] = handle;
	app_task_used[i] = 1;

	if (out_handle)
		*out_handle = (loader_task_t)handle;

	return 0;
}

void loader_task_delete(loader_task_t handle)
{
	TaskHandle_t self = xTaskGetCurrentTaskHandle();
	TaskHandle_t h = (TaskHandle_t)handle;
	int i;

	if (!h)
	{
		for (i = 0; i < LOADER_MAX_TASKS; i++)
		{
			if (app_task_used[i] && app_task_handle[i] == self)
			{
				app_task_used[i] = 0;
				app_task_handle[i] = NULL;
			}
		}
		vTaskDelete(NULL);
		return;
	}

	for (i = 0; i < LOADER_MAX_TASKS; i++)
	{
		if (app_task_used[i] && app_task_handle[i] == h)
		{
			app_task_used[i] = 0;
			app_task_handle[i] = NULL;
			break;
		}
	}

	vTaskDelete(h);
}

void loader_task_yield(void)
{
	taskYIELD();
}

void loader_task_delay_ms(uint32_t ms)
{
	if (ms == 0)
	{
		taskYIELD();
	}
	else
	{
		vTaskDelay(pdMS_TO_TICKS(ms));
	}
}

int loader_set_return_command(const char *cmdline)
{
	if (!cmdline)
	{
		return_cmd_set = 0;
		return_cmd[0] = '\0';
		return 0;
	}

	strncpy(return_cmd, cmdline, LOADER_COMMAND_MAX);
	return_cmd[LOADER_COMMAND_MAX] = '\0';
	return_cmd_set = 1;
	return 0;
}

int loader_take_return_command(char *buf, int size)
{
	int len;

	if (!return_cmd_set)
		return 0;

	len = (int)strlen(return_cmd);
	if (len >= size)
		len = size - 1;

	if (len > 0)
		memcpy(buf, return_cmd, (size_t)len);
	buf[len] = '\0';

	return_cmd_set = 0;
	return_cmd[0] = '\0';
	return 1;
}

void msleep(int ms)
{
	if (xTaskGetSchedulerState() == taskSCHEDULER_RUNNING)
	{
		if (ms <= 0)
		{
			taskYIELD();
		}
		else
		{
			vTaskDelay(pdMS_TO_TICKS((uint32_t)ms));
		}
	}
	else
	{
		int t, cycles, limit;

		limit = sysclk / 5000;
		if (limit < 10000)
			limit = 10000;

		while (ms-- > 0)
		{
			t = ticks;
			for (cycles = 0; cycles < limit && t == ticks; cycles++);
		}
	}
}

void vApplicationGetIdleTaskMemory(StaticTask_t **ppxIdleTaskTCBBuffer,
	StackType_t **ppxIdleTaskStackBuffer,
	uint32_t *pulIdleTaskStackSize)
{
	*ppxIdleTaskTCBBuffer = &idle_tcb;
	*ppxIdleTaskStackBuffer = idle_stack;
	*pulIdleTaskStackSize = configMINIMAL_STACK_SIZE;
}

void vApplicationStackOverflowHook(TaskHandle_t xTask, char *pcTaskName)
{
	(void)xTask;
	(void)pcTaskName;
	taskDISABLE_INTERRUPTS();
	for (;;);
}

void vApplicationMallocFailedHook(void)
{
	taskDISABLE_INTERRUPTS();
	for (;;);
}
