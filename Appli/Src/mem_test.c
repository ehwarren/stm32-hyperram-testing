// ============================================================================
// Multi-Task Memory Stress Test
// ============================================================================
// This test spawns multiple FreeRTOS tasks that concurrently access large
// memory buffers (TEST_SIZE like CACHE.9) to stress test external memory
// under context switching conditions. Runs INFINITELY until error detected.
// ============================================================================
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#include "cmsis_os2.h"
#include "main.h"


#define TEST_SIZE (768 * 1024) // 768K entries = 3MB (4 bytes per entry)
#define STATIC_TEST_SIZE 1024 // 1KB static buffer to avoid stack overflow
__attribute__((aligned(32))) static uint32_t static_buffer[STATIC_TEST_SIZE];
__attribute__((section(".dma_ram"), aligned(32))) uint32_t dma_buffer[256] = {0};

/// Number of concurrent stress test tasks
#define MT_NUM_TASKS 4

/// Stack size per task (bytes) - needs to be larger for big buffer operations
#define MT_TASK_STACK_SIZE (4 * 1024)

/// Multi-task test context shared between tasks
typedef struct
{
    volatile uint32_t  task_errors[MT_NUM_TASKS];     ///< Error count per task
    volatile uint32_t  task_iterations[MT_NUM_TASKS]; ///< Completed iterations per task
    volatile uint32_t *dynamic_buffer1;               ///< First large dynamic buffer (like CACHE.9)
    volatile uint32_t *dynamic_buffer2;               ///< Second large dynamic buffer (like CACHE.9)
    volatile bool      test_running;                  ///< Flag to signal tasks to stop
    volatile uint32_t  total_iteration;               ///< Global iteration counter
    osMutexId_t        buffer_mutex;                  ///< Mutex for buffer access coordination
} mt_test_context_t;

/// Global test context (must be accessible to all tasks)
static mt_test_context_t mt_ctx;

/// Task handles for cleanup
static osThreadId_t mt_task_handles[MT_NUM_TASKS];

/// Task attributes - using different priorities to force context switches
static const osThreadAttr_t mt_task_attrs[MT_NUM_TASKS] = {
    {.name = "external_mt_0", .stack_size = MT_TASK_STACK_SIZE, .priority = osPriorityNormal},
    {.name = "external_mt_1", .stack_size = MT_TASK_STACK_SIZE, .priority = osPriorityAboveNormal},
    {.name = "external_mt_2", .stack_size = MT_TASK_STACK_SIZE, .priority = osPriorityNormal},
    {.name = "external_mt_3", .stack_size = MT_TASK_STACK_SIZE, .priority = osPriorityBelowNormal},
};

/// Shared buffer mutex attributes
static const osMutexAttr_t mt_mutex_attrs = {
    .name      = "mem_test_mutex",
    .attr_bits = osMutexRecursive | osMutexPrioInherit,
};

/**
 * @brief Memory stress task function - similar patterns to CACHE.9
 *
 * Each task performs the following:
 * 1. Write patterns to dynamic buffers
 * 2. Validate patterns
 * 3. Cross-memory transfers between cached/uncached regions
 * 4. Verify transfers
 *
 * @param argument Task ID (0 to MT_NUM_TASKS-1)
 */
static void memory_stress_task(void *argument)
{
    uint32_t task_id      = (uint32_t)(uintptr_t)argument;
    uint32_t local_errors = 0;
    uint32_t iteration    = 0;

    // Each task works on different portions of the large buffers
    size_t chunk_size = TEST_SIZE / MT_NUM_TASKS;
    size_t my_offset  = task_id * chunk_size;

    while (mt_ctx.test_running)
    {
        iteration++;
        mt_ctx.task_iterations[task_id] = iteration;

        // Use iteration-based patterns like CACHE.9
        uint32_t base1 = 0x10000000 + (task_id << 24) + iteration;
        uint32_t base2 = 0x20000000 + (task_id << 24) + (iteration * 2);

        // ============ Step 1: Write patterns to my chunk of dynamic_buffer1 ============
        for (size_t i = 0; i < chunk_size; i++)
        {
            mt_ctx.dynamic_buffer1[my_offset + i] = base1 + (i * 3);
        }

        // ============ Step 2: Write patterns to my chunk of dynamic_buffer2 ============
        for (size_t i = 0; i < chunk_size; i++)
        {
            mt_ctx.dynamic_buffer2[my_offset + i] = (i % 2 == 0) ? base2 + i : base2 - i;
        }

        // Delay to force context switch to any ready task (regardless of priority)
        osDelay(1);

        // ============ Step 3: Validate dynamic_buffer1 ============
        for (size_t i = 0; i < chunk_size; i++)
        {
            uint32_t expected = base1 + (i * 3);
            if (mt_ctx.dynamic_buffer1[my_offset + i] != expected)
            {
                local_errors++;
                mt_ctx.task_errors[task_id] = local_errors;
            }
        }

        // ============ Step 4: Validate dynamic_buffer2 ============
        for (size_t i = 0; i < chunk_size; i++)
        {
            uint32_t expected = (i % 2 == 0) ? base2 + i : base2 - i;
            if (mt_ctx.dynamic_buffer2[my_offset + i] != expected)
            {
                local_errors++;
                mt_ctx.task_errors[task_id] = local_errors;
            }
        }

        // Delay again to force context switch
        osDelay(1);

        // ============ Step 5: Cross-memory transfers (task 0 & 1 do DMA transfers) ============
        if (task_id == 0)
        {
            // Transfer from dynamic_buffer1 to static_buffer (cached to cached)
            for (size_t i = 0; i < STATIC_TEST_SIZE && i < chunk_size; i++)
            {
                static_buffer[i] = mt_ctx.dynamic_buffer1[my_offset + i] + 0x1000;
            }

            // Transfer from static_buffer to DMA buffer (cached to uncached)
            for (size_t i = 0; i < 256; i++)
            {
                dma_buffer[i] = static_buffer[i % STATIC_TEST_SIZE] ^ 0xFFFF;
            }
        }
        else if (task_id == 1)
        {
            // Transfer from DMA buffer to dynamic_buffer2 (uncached to cached)
            for (size_t i = 0; i < 256; i++)
            {
                mt_ctx.dynamic_buffer2[my_offset + i] = dma_buffer[i] + 0x2000;
            }
        }

        // ============ Step 6: Validate cross-transfers (task 0 validates) ============
        if (task_id == 0 && iteration > 1)
        {
            // Validate static_buffer
            for (size_t i = 0; i < STATIC_TEST_SIZE && i < chunk_size; i++)
            {
                uint32_t src_expected = base1 + (i * 3);
                uint32_t expected     = src_expected + 0x1000;
                if (static_buffer[i] != expected)
                {
                    local_errors++;
                    mt_ctx.task_errors[task_id] = local_errors;
                }
            }

            // Validate DMA buffer
            for (size_t i = 0; i < 256; i++)
            {
                uint32_t static_idx   = i % STATIC_TEST_SIZE;
                uint32_t src_expected = base1 + (static_idx * 3) + 0x1000;
                uint32_t expected     = src_expected ^ 0xFFFF;
                if (dma_buffer[i] != expected)
                {
                    local_errors++;
                    mt_ctx.task_errors[task_id] = local_errors;
                }
            }
        }

        // Store error count
        mt_ctx.task_errors[task_id] = local_errors;

        // Small delay every iteration to force context switches regardless of priority
        osDelay(1);
    }

    osThreadExit();
}


void StartMemTest() {
	SCB_EnableDCache();

    // ============ Initialize test context ============
    memset(&mt_ctx, 0, sizeof(mt_ctx));
    mt_ctx.test_running = true;

    // Create mutex for buffer access coordination
    mt_ctx.buffer_mutex = osMutexNew(&mt_mutex_attrs);
    if (mt_ctx.buffer_mutex == NULL) {
    	return;
    }

    mt_ctx.dynamic_buffer1 = (volatile uint32_t *)malloc(TEST_SIZE * sizeof(uint32_t));
    mt_ctx.dynamic_buffer2 = (volatile uint32_t *)malloc(TEST_SIZE * sizeof(uint32_t));

    if (mt_ctx.dynamic_buffer1 == NULL || mt_ctx.dynamic_buffer2 == NULL) {
    	return;
    }

    // ============ Spawn test tasks ============
    for (int i = 0; i < MT_NUM_TASKS; i++)
    {
        mt_task_handles[i] = osThreadNew(memory_stress_task, (void *)(uintptr_t)i, &mt_task_attrs[i]);
        if (mt_task_handles[i] == NULL)
        {
            mt_ctx.test_running = false;
            return;
        }
    }

    // ============ Monitor loop - runs forever until error ============
    bool     found_error           = false;

    while (!found_error)
    {
    	osThreadFlagsWait(0x1U, osFlagsWaitAny, 500);

        // Calculate totals
        uint32_t total_iterations = 0;
        uint32_t total_errors     = 0;

        static bool toggle_led = false;

        for (int i = 0; i < MT_NUM_TASKS; i++)
        {
            total_iterations += mt_ctx.task_iterations[i];
            total_errors += mt_ctx.task_errors[i];
        }
        HAL_GPIO_WritePin(GPIOA, GPIO_PIN_3, toggle_led ? GPIO_PIN_RESET : GPIO_PIN_SET);
        toggle_led = !toggle_led;

        mt_ctx.total_iteration = total_iterations;

        // Log progress
        if (total_errors > 0)
        {
            // TODO: output LED indication

            // Log per-task errors
            // for (int i = 0; i < MT_NUM_TASKS; i++)
            // {
            //     if (mt_ctx.task_errors[i] > 0)
            //     {
            //         snprintf(msg, sizeof(msg), "  Task %d: %u iterations, %u errors", i,
            //                  (unsigned)mt_ctx.task_iterations[i], (unsigned)mt_ctx.task_errors[i]);
            //         TEST_MESSAGE(msg);
            //     }
            // }
        	while(true) {
        		HAL_GPIO_WritePin(GPIOA, GPIO_PIN_3, toggle_led ? GPIO_PIN_RESET : GPIO_PIN_SET);
        		toggle_led = !toggle_led;
        		osDelay(50);

        	}
            found_error = true;
        }
        else
        {
            // Success log
            //TODO: output LED indication
            // snprintf(msg, sizeof(msg), "Iteration %u - OK (%u iterations/sec)", (unsigned)total_iterations,
            //          (unsigned)((total_iterations - last_total_iterations) * 2)); // *2 because 500ms interval
            // TEST_MESSAGE(msg);
//            last_total_iterations = total_iterations;
        }
    }

    //Turn off LED 2 to signal we found an error
    HAL_GPIO_WritePin(GPIOM, LED2_Pin, GPIO_PIN_SET);

    // ============ Error detected - stop tasks and cleanup ============
    mt_ctx.test_running = false;
    osDelay(100); // Give tasks time to stop

    // Terminate tasks
    for (int i = 0; i < MT_NUM_TASKS; i++)
    {
        if (mt_task_handles[i] != NULL)
        {
            osThreadTerminate(mt_task_handles[i]);
        }
    }

    // ============ Cleanup ============
    if (mt_ctx.dynamic_buffer1 != NULL)
    {
        free((void *)mt_ctx.dynamic_buffer1);
    }
    if (mt_ctx.dynamic_buffer2 != NULL)
    {
        free((void *)mt_ctx.dynamic_buffer2);
    }
    if (mt_ctx.buffer_mutex != NULL)
    {
        osMutexDelete(mt_ctx.buffer_mutex);
    }
}
