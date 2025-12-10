/**
 * @file w956d8.c
 * @brief Driver for Winbond W956D8MBYA5I HyperRAM
 * @copyright Copyright (C) 2025 Bia Neurosciences. All rights reserved.
 */

#include <stdbool.h>
#include <string.h>

#include "w956d8.h"

/* ============================================================================
 * Private Definitions
 * ============================================================================ */

static const char *const TAG = "D:w956d8";

/** Driver state (singleton pattern) */
static struct
{
    XSPI_HandleTypeDef *xspi_handle;
    bool                initialized;
} g_driver;

/* ============================================================================
 * Internal Register Access Functions
 * ============================================================================ */

/**
 * @brief Read a 16-bit register from HyperRAM register space
 * @param reg_addr Register address (word address as per HyperRAM datasheet)
 * @param value Pointer to store the read value
 * @return 0 on success, error code otherwise
 *
 * @note STM32 XSPI uses byte addressing while HyperRAM registers use word addressing.
 *       Per STM32H7RS reference manual: "The software needs to multiply the address
 *       by two when accessing the memory registers."
 */
static error_t w956d8_reg_read_internal(uint32_t reg_addr, uint16_t *value)
{
    if (!g_driver.initialized)
    {
        return -1;
    }

    if (value == NULL)
    {
        return -1;
    }

    // Convert word address to byte address for XSPI
    // STM32 XSPI uses byte addressing, HyperRAM registers use word addressing
    uint32_t byte_addr = reg_addr * 2;

    XSPI_HyperbusCmdTypeDef sCommand = {0};
    sCommand.AddressSpace            = HAL_XSPI_REGISTER_ADDRESS_SPACE;
    sCommand.AddressWidth            = HAL_XSPI_ADDRESS_32_BITS;
    sCommand.Address                 = byte_addr;
    sCommand.DQSMode                 = HAL_XSPI_DQS_ENABLE;
    sCommand.DataLength              = sizeof(uint16_t);
    sCommand.DataMode                = HAL_XSPI_DATA_8_LINES;

    if (HAL_XSPI_HyperbusCmd(g_driver.xspi_handle, &sCommand, HAL_XSPI_TIMEOUT_DEFAULT_VALUE) != HAL_OK)
    {
        return -1;
    }

    uint8_t data[2] = {0};
    if (HAL_XSPI_Receive(g_driver.xspi_handle, data, HAL_XSPI_TIMEOUT_DEFAULT_VALUE) != HAL_OK)
    {
        return -1;
    }

    // Data arrives in little-endian format via STM32 XSPI:
    // data[0] = low byte (RG[7:0])
    // data[1] = high byte (RG[15:8])
    *value = (uint16_t)(data[0] | (data[1] << 8));

    return 0;
}

/**
 * @brief Write a 16-bit register to HyperRAM register space
 * @param reg_addr Register address (word address as per HyperRAM datasheet)
 * @param value Value to write
 * @return 0 on success, error code otherwise
 *
 * @note STM32 XSPI uses byte addressing while HyperRAM registers use word addressing.
 *       Per STM32H7RS reference manual: "The software needs to multiply the address
 *       by two when accessing the memory registers."
 */
static error_t w956d8_reg_write_internal(uint32_t reg_addr, uint16_t value)
{
    if (!g_driver.initialized)
    {
        return -1;
    }

    // Convert word address to byte address for XSPI
    // STM32 XSPI uses byte addressing, HyperRAM registers use word addressing
    uint32_t byte_addr = reg_addr * 2;

    XSPI_HyperbusCmdTypeDef sCommand;
    sCommand.AddressSpace = HAL_XSPI_REGISTER_ADDRESS_SPACE;
    sCommand.AddressWidth = HAL_XSPI_ADDRESS_32_BITS;
    sCommand.Address      = byte_addr;
    sCommand.DQSMode      = HAL_XSPI_DQS_ENABLE;
    sCommand.DataLength   = sizeof(uint16_t);
    sCommand.DataMode     = HAL_XSPI_DATA_8_LINES;

    if (HAL_XSPI_HyperbusCmd(g_driver.xspi_handle, &sCommand, HAL_XSPI_TIMEOUT_DEFAULT_VALUE) != HAL_OK)
    {
        return -1;
    }

    if (HAL_XSPI_Transmit(g_driver.xspi_handle, (uint8_t *)&value, HAL_XSPI_TIMEOUT_DEFAULT_VALUE) != HAL_OK)
    {
        return -1;
    }

    return 0;
}

/* ============================================================================
 * Initialization Functions
 * ============================================================================ */

error_t w956d8_init(XSPI_HandleTypeDef *xspi_handle)
{
    if (xspi_handle == NULL)
    {
        return -1;
    }

    if (g_driver.initialized)
    {
        return 0;
    }

    g_driver.xspi_handle = xspi_handle;
    g_driver.initialized = true;

    return 0;
}

void w956d8_deinit(void)
{
    g_driver.xspi_handle = NULL;
    g_driver.initialized = false;
}

/* ============================================================================
 * Device Identification - Low Level
 * ============================================================================ */

error_t w956d8_read_id_register0(uint16_t *value)
{
    if (value == NULL)
    {
        return -1;
    }
    return w956d8_reg_read_internal(W956D8_REG_IR0, value);
}

error_t w956d8_read_id_register1(uint16_t *value)
{
    if (value == NULL)
    {
        return -1;
    }
    return w956d8_reg_read_internal(W956D8_REG_IR1, value);
}

/* ============================================================================
 * Device Identification - High Level
 * ============================================================================ */

error_t w956d8_read_device_info(w956d8_device_info_t *info)
{
    if (info == NULL)
    {
        return -1;
    }

    uint16_t ir0 = 0;
    uint16_t ir1 = 0;

    CHECK_STATUS(w956d8_read_id_register0(&ir0));
    CHECK_STATUS(w956d8_read_id_register1(&ir1));

    // Parse IR0 fields
    w956d8_reg_ir0_t *ir0_parsed = (w956d8_reg_ir0_t *)&ir0;
    info->manufacturer           = ir0_parsed->manufacturer;
    info->col_addr_bits          = ir0_parsed->col_addr_bits;
    info->row_addr_bits          = ir0_parsed->row_addr_bits;
    info->die_address            = ir0_parsed->mcp_die_addr;

    // Parse IR1 fields
    w956d8_reg_ir1_t *ir1_parsed = (w956d8_reg_ir1_t *)&ir1;
    info->device_type            = ir1_parsed->device_type;

    return 0;
}

error_t w956d8_verify_device_id(void)
{
    w956d8_device_info_t info;
    CHECK_STATUS(w956d8_read_device_info(&info));

    if (info.manufacturer != W956D8_MANUFACTURER_WINBOND)
    {
        return -1;
    }

    if (info.device_type != W956D8_DEVICE_TYPE_HYPERRAM_20)
    {
        return -1;
    }

    return 0;
}

/* ============================================================================
 * Configuration Register Access - Low Level
 * ============================================================================ */

error_t w956d8_read_config_register0(uint16_t *value)
{
    if (value == NULL)
    {
        return -1;
    }
    return w956d8_reg_read_internal(W956D8_REG_CR0, value);
}

error_t w956d8_write_config_register0(uint16_t value) { return w956d8_reg_write_internal(W956D8_REG_CR0, value); }

error_t w956d8_read_config_register1(uint16_t *value)
{
    if (value == NULL)
    {
        return -1;
    }
    return w956d8_reg_read_internal(W956D8_REG_CR1, value);
}

error_t w956d8_write_config_register1(uint16_t value) { return w956d8_reg_write_internal(W956D8_REG_CR1, value); }

/* ============================================================================
 * Configuration - High Level
 * ============================================================================ */

error_t w956d8_get_config(w956d8_config_t *config)
{
    if (config == NULL)
    {
        return -1;
    }

    uint16_t cr0 = 0;
    uint16_t cr1 = 0;

    CHECK_STATUS(w956d8_read_config_register0(&cr0));
    CHECK_STATUS(w956d8_read_config_register1(&cr1));

    // Parse CR0 fields
    w956d8_reg_cr0_t *cr0_parsed = (w956d8_reg_cr0_t *)&cr0;
    config->burst_length         = (w956d8_burst_length_t)cr0_parsed->burst_length;
    config->hybrid_burst_en      = (cr0_parsed->hybrid_burst_en != 0);
    config->fixed_latency_en     = (cr0_parsed->fixed_latency_en != 0);
    config->initial_latency      = (w956d8_initial_latency_t)cr0_parsed->initial_latency;
    config->drive_strength       = (w956d8_drive_strength_t)cr0_parsed->drive_strength;

    // Parse CR1 fields
    w956d8_reg_cr1_t *cr1_parsed = (w956d8_reg_cr1_t *)&cr1;
    config->clock_type           = (w956d8_clock_type_t)cr1_parsed->clock_type;
    config->partial_refresh      = (w956d8_partial_refresh_t)cr1_parsed->partial_refresh;

    return 0;
}

error_t w956d8_set_config(const w956d8_config_t *config)
{
    if (config == NULL)
    {
        return -1;
    }

    // Read current register values to preserve reserved bits
    uint16_t cr0 = 0;
    uint16_t cr1 = 0;

    CHECK_STATUS(w956d8_read_config_register0(&cr0));
    CHECK_STATUS(w956d8_read_config_register1(&cr1));

    // Modify CR0 fields
    w956d8_reg_cr0_t *cr0_mod = (w956d8_reg_cr0_t *)&cr0;
    cr0_mod->burst_length     = config->burst_length;
    cr0_mod->hybrid_burst_en  = config->hybrid_burst_en ? 1 : 0;
    cr0_mod->fixed_latency_en = config->fixed_latency_en ? 1 : 0;
    cr0_mod->initial_latency  = config->initial_latency;
    cr0_mod->drive_strength   = config->drive_strength;
    // Keep reserved bits as 0xF and deep_power_down as 1 (normal operation)
    cr0_mod->reserved        = 0xF;
    cr0_mod->deep_power_down = 1;

    // Modify CR1 fields
    w956d8_reg_cr1_t *cr1_mod = (w956d8_reg_cr1_t *)&cr1;
    cr1_mod->clock_type       = config->clock_type;
    cr1_mod->partial_refresh  = config->partial_refresh;
    // Keep reserved bits
    cr1_mod->reserved_7    = 1;
    cr1_mod->reserved_15_8 = 0xFF;
    cr1_mod->hybrid_sleep  = 0; // Normal operation

    // Write back both registers
    CHECK_STATUS(w956d8_write_config_register0(cr0));
    CHECK_STATUS(w956d8_write_config_register1(cr1));

    return 0;
}

/* ============================================================================
 * Individual Setting Functions (read-modify-write helpers)
 * ============================================================================ */

error_t w956d8_set_burst_length(w956d8_burst_length_t burst_length)
{
    uint16_t cr0 = 0;
    CHECK_STATUS(w956d8_read_config_register0(&cr0));

    w956d8_reg_cr0_t *cr0_mod = (w956d8_reg_cr0_t *)&cr0;
    cr0_mod->burst_length     = burst_length;

    return w956d8_write_config_register0(cr0);
}

error_t w956d8_set_initial_latency(w956d8_initial_latency_t latency)
{
    uint16_t cr0 = 0;
    CHECK_STATUS(w956d8_read_config_register0(&cr0));

    w956d8_reg_cr0_t *cr0_mod = (w956d8_reg_cr0_t *)&cr0;
    cr0_mod->initial_latency  = latency;

    return w956d8_write_config_register0(cr0);
}

error_t w956d8_set_drive_strength(w956d8_drive_strength_t strength)
{
    uint16_t cr0 = 0;
    CHECK_STATUS(w956d8_read_config_register0(&cr0));

    w956d8_reg_cr0_t *cr0_mod = (w956d8_reg_cr0_t *)&cr0;
    cr0_mod->drive_strength   = strength;

    return w956d8_write_config_register0(cr0);
}

error_t w956d8_set_clock_type(w956d8_clock_type_t clock_type)
{
    uint16_t cr1 = 0;
    CHECK_STATUS(w956d8_read_config_register1(&cr1));

    w956d8_reg_cr1_t *cr1_mod = (w956d8_reg_cr1_t *)&cr1;
    cr1_mod->clock_type       = clock_type;

    return w956d8_write_config_register1(cr1);
}

error_t w956d8_set_fixed_latency(bool enable)
{
    uint16_t cr0 = 0;
    CHECK_STATUS(w956d8_read_config_register0(&cr0));

    w956d8_reg_cr0_t *cr0_mod = (w956d8_reg_cr0_t *)&cr0;
    cr0_mod->fixed_latency_en = enable ? 1 : 0;

    return w956d8_write_config_register0(cr0);
}

error_t w956d8_set_partial_refresh(w956d8_partial_refresh_t refresh)
{
    uint16_t cr1 = 0;
    CHECK_STATUS(w956d8_read_config_register1(&cr1));

    w956d8_reg_cr1_t *cr1_mod = (w956d8_reg_cr1_t *)&cr1;
    cr1_mod->partial_refresh  = refresh;

    return w956d8_write_config_register1(cr1);
}

error_t w956d8_set_legacy_burst(bool enable)
{
    uint16_t cr0 = 0;
    CHECK_STATUS(w956d8_read_config_register0(&cr0));

    w956d8_reg_cr0_t *cr0_mod = (w956d8_reg_cr0_t *)&cr0;
    cr0_mod->hybrid_burst_en  = enable ? 1 : 0;

    return w956d8_write_config_register0(cr0);
}

/* ============================================================================
 * Memory Access Functions
 * ============================================================================ */

error_t w956d8_mem_read(uint8_t *pData, uint32_t readAddr, uint32_t readSize)
{
    if (!g_driver.initialized)
    {
        return -1;
    }

    if (pData == NULL || readSize == 0)
    {
        return -1;
    }

    XSPI_HyperbusCmdTypeDef sCommand = {0};
    sCommand.AddressSpace            = HAL_XSPI_MEMORY_ADDRESS_SPACE;
    sCommand.AddressWidth            = HAL_XSPI_ADDRESS_32_BITS;
    sCommand.Address                 = readAddr;
    sCommand.DQSMode                 = HAL_XSPI_DQS_ENABLE;
    sCommand.DataLength              = readSize;
    sCommand.DataMode                = HAL_XSPI_DATA_8_LINES;

    if (HAL_XSPI_HyperbusCmd(g_driver.xspi_handle, &sCommand, HAL_XSPI_TIMEOUT_DEFAULT_VALUE) != HAL_OK)
    {
        return -1;
    }

    if (HAL_XSPI_Receive(g_driver.xspi_handle, pData, HAL_XSPI_TIMEOUT_DEFAULT_VALUE) != HAL_OK)
    {
        return -1;
    }

    return 0;
}

error_t w956d8_mem_write(uint8_t *pData, uint32_t writeAddr, uint32_t writeSize)
{
    if (!g_driver.initialized)
    {
        return -1;
    }

    if (pData == NULL || writeSize == 0)
    {
        return -1;
    }

    XSPI_HyperbusCmdTypeDef sCommand = {0};
    sCommand.AddressSpace            = HAL_XSPI_MEMORY_ADDRESS_SPACE;
    sCommand.AddressWidth            = HAL_XSPI_ADDRESS_32_BITS;
    sCommand.Address                 = writeAddr;
    sCommand.DQSMode                 = HAL_XSPI_DQS_ENABLE;
    sCommand.DataLength              = writeSize;
    sCommand.DataMode                = HAL_XSPI_DATA_8_LINES;

    if (HAL_XSPI_HyperbusCmd(g_driver.xspi_handle, &sCommand, HAL_XSPI_TIMEOUT_DEFAULT_VALUE) != HAL_OK)
    {
        return -1;
    }

    if (HAL_XSPI_Transmit(g_driver.xspi_handle, pData, HAL_XSPI_TIMEOUT_DEFAULT_VALUE) != HAL_OK)
    {
        return -1;
    }

    return 0;
}

/* ============================================================================
 * Testing Functions
 * ============================================================================ */

error_t w956d8_test_device(uint32_t baseAddress)
{
    uint32_t *hyperram_mem_mapped = (uint32_t *)(uintptr_t)(baseAddress);
    *hyperram_mem_mapped          = 0xDEADBEEF;
    HAL_Delay(10);

    if (*hyperram_mem_mapped != 0xDEADBEEF)
    {
        return -1;
    }

    return 0;
}
