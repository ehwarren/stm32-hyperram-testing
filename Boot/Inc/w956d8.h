/**
 * @file w956d8.h
 * @brief Driver for Winbond W956D8MBYA5I HyperRAM
 * @copyright Copyright (C) 2025 Bia Neurosciences. All rights reserved.
 */

#ifndef W956D8_H
#define W956D8_H

#include <stdbool.h>
#include <stdint.h>

#define CHECK_STATUS(expr)           \
    {                                \
        error_t status = (expr);     \
        if (status != 0) \
            return status;           \
    }

typedef int32_t error_t;

#include "stm32h7rsxx_hal.h"

#if defined(__cplusplus)
extern "C" {
#endif

/* ============================================================================
 * Register Addresses
 * ============================================================================ */

/// @brief W956D8 Register Addresses
/// @note Register space is accessed via CA[46]=1 in HyperBus protocol
typedef enum {
    W956D8_REG_IR0 = 0x0000, ///< Identification Register 0 (Read-Only)
    W956D8_REG_IR1 = 0x0001, ///< Identification Register 1 (Read-Only)
    W956D8_REG_CR0 = 0x0800, ///< Configuration Register 0 (Read/Write)
    W956D8_REG_CR1 = 0x0801, ///< Configuration Register 1 (Read/Write)
} w956d8_reg_addr_t;

/* ============================================================================
 * Register Bit-Field Structures
 * ============================================================================ */

/// @brief Identification Register 0 (IR0) - Read-Only
/// @note Default value depends on device configuration
///       For W956D8MBYA5I 64Mb: Manufacturer=0x6, Col=9, Row=13
typedef struct
{
    uint16_t manufacturer : 4;  ///< [3:0] Manufacturer ID (0x6 = Winbond)
    uint16_t col_addr_bits : 4; ///< [7:4] Column address bit count
    uint16_t row_addr_bits : 5; ///< [12:8] Row address bit count
    uint16_t reserved : 1;      ///< [13] Reserved
    uint16_t mcp_die_addr : 2;  ///< [15:14] MCP Die Address
} w956d8_reg_ir0_t;

/// @brief Identification Register 1 (IR1) - Read-Only
/// @note Device type 0x1 = HyperRAM 2.0
typedef struct
{
    uint16_t device_type : 4; ///< [3:0] Device Type (0x1 = HyperRAM 2.0)
    uint16_t reserved : 12;   ///< [15:4] Reserved
} w956d8_reg_ir1_t;

/// @brief Configuration Register 0 (CR0) - Read/Write
/// @note Default value: 0x8F2F
typedef struct
{
    uint16_t burst_length : 2;     ///< [1:0] Burst length
    uint16_t hybrid_burst_en : 1;  ///< [2] Hybrid burst enable (1=Legacy wrapped)
    uint16_t fixed_latency_en : 1; ///< [3] Fixed latency enable (1=Fixed 2x)
    uint16_t initial_latency : 4;  ///< [7:4] Initial latency
    uint16_t reserved : 4;         ///< [11:8] Reserved (keep 0xF)
    uint16_t drive_strength : 3;   ///< [14:12] Drive strength
    uint16_t deep_power_down : 1;  ///< [15] Deep power down (1=Normal, 0=DPD)
} w956d8_reg_cr0_t;

/// @brief Configuration Register 1 (CR1) - Read/Write
/// @note Default value: 0xFFC1
typedef struct
{
    uint16_t refresh_interval : 2; ///< [1:0] Distributed refresh interval (Read-Only)
    uint16_t partial_refresh : 3;  ///< [4:2] Partial array refresh
    uint16_t hybrid_sleep : 1;     ///< [5] Hybrid sleep (1=Enter HS, 0=Normal)
    uint16_t clock_type : 1;       ///< [6] Master clock type (1=Single-ended, 0=Differential)
    uint16_t reserved_7 : 1;       ///< [7] Reserved (keep 1)
    uint16_t reserved_15_8 : 8;    ///< [15:8] Reserved (keep 0xFF)
} w956d8_reg_cr1_t;

/* ============================================================================
 * Enumeration Types for Register Fields
 * ============================================================================ */

/// @brief Burst length values (CR0[1:0])
typedef enum {
    W956D8_BURST_128_BYTES = 0, ///< 128 bytes (64 words)
    W956D8_BURST_64_BYTES  = 1, ///< 64 bytes (32 words)
    W956D8_BURST_16_BYTES  = 2, ///< 16 bytes (8 words)
    W956D8_BURST_32_BYTES  = 3, ///< 32 bytes (16 words) - Default
} w956d8_burst_length_t;

/// @brief Initial latency values (CR0[7:4])
/// @note Latency in clock cycles at maximum operating frequency
typedef enum {
    W956D8_LATENCY_5_CLOCKS = 0x0, ///< 5 clocks @ 133MHz max
    W956D8_LATENCY_6_CLOCKS = 0x1, ///< 6 clocks @ 166MHz max
    W956D8_LATENCY_7_CLOCKS = 0x2, ///< 7 clocks @ 200MHz max - Default
    W956D8_LATENCY_3_CLOCKS = 0xE, ///< 3 clocks @ 83MHz max
    W956D8_LATENCY_4_CLOCKS = 0xF, ///< 4 clocks @ 100MHz max
} w956d8_initial_latency_t;

/// @brief Drive strength values (CR0[14:12])
typedef enum {
    W956D8_DRIVE_34_OHM  = 0, ///< 34 Ohm - Default
    W956D8_DRIVE_115_OHM = 1, ///< 115 Ohm
    W956D8_DRIVE_67_OHM  = 2, ///< 67 Ohm
    W956D8_DRIVE_46_OHM  = 3, ///< 46 Ohm
    W956D8_DRIVE_27_OHM  = 5, ///< 27 Ohm
    W956D8_DRIVE_22_OHM  = 6, ///< 22 Ohm
    W956D8_DRIVE_19_OHM  = 7, ///< 19 Ohm
} w956d8_drive_strength_t;

/// @brief Master clock type values (CR1[6])
typedef enum {
    W956D8_CLOCK_DIFFERENTIAL = 0, ///< Differential CK/CK#
    W956D8_CLOCK_SINGLE_ENDED = 1, ///< Single-ended CK only - Default
} w956d8_clock_type_t;

/// @brief Partial array refresh values (CR1[4:2])
typedef enum {
    W956D8_REFRESH_FULL_ARRAY     = 0, ///< Full array refresh - Default
    W956D8_REFRESH_BOTTOM_HALF    = 1, ///< Bottom half array
    W956D8_REFRESH_BOTTOM_QUARTER = 2, ///< Bottom quarter array
    W956D8_REFRESH_BOTTOM_EIGHTH  = 3, ///< Bottom eighth array
    W956D8_REFRESH_NONE           = 4, ///< No refresh
    W956D8_REFRESH_TOP_HALF       = 5, ///< Top half array
    W956D8_REFRESH_TOP_QUARTER    = 6, ///< Top quarter array
    W956D8_REFRESH_TOP_EIGHTH     = 7, ///< Top eighth array
} w956d8_partial_refresh_t;

/* ============================================================================
 * Device Info and Configuration Structures
 * ============================================================================ */

/// @brief Device identification information (parsed from IR0/IR1)
typedef struct
{
    uint8_t manufacturer;  ///< Manufacturer ID (0x6 for Winbond)
    uint8_t device_type;   ///< Device type (0x1 for HyperRAM 2.0)
    uint8_t row_addr_bits; ///< Row address bit count (13 for 64Mbit)
    uint8_t col_addr_bits; ///< Column address bit count (9 for 64Mbit)
    uint8_t die_address;   ///< MCP die address
} w956d8_device_info_t;

/// @brief Device configuration (parsed from CR0/CR1)
typedef struct
{
    w956d8_burst_length_t    burst_length;     ///< Burst length setting
    w956d8_initial_latency_t initial_latency;  ///< Initial latency setting
    w956d8_drive_strength_t  drive_strength;   ///< Output drive strength
    w956d8_clock_type_t      clock_type;       ///< Master clock type
    w956d8_partial_refresh_t partial_refresh;  ///< Partial array refresh
    bool                     fixed_latency_en; ///< Fixed latency enable
    bool                     hybrid_burst_en;  ///< Hybrid burst enable
} w956d8_config_t;

/* ============================================================================
 * Expected Device Values
 * ============================================================================ */

#define W956D8_MANUFACTURER_WINBOND 0x06    ///< Winbond manufacturer ID
#define W956D8_DEVICE_TYPE_HYPERRAM_20 0x01 ///< HyperRAM 2.0 device type

/* ============================================================================
 * Public API Functions
 * ============================================================================ */

/// @brief Initialize the W956D8 driver (singleton pattern)
/// @param xspi_handle Pointer to the initialized XSPI handle
/// @return ERROR_SUCCESS on success, error code otherwise
error_t w956d8_init(XSPI_HandleTypeDef *xspi_handle);

/// @brief Deinitialize the W956D8 driver
void w956d8_deinit(void);

/* --------------------------------------------------------------------------
 * Device Identification - Low Level
 * -------------------------------------------------------------------------- */

/// @brief Read Identification Register 0 (IR0) raw value
/// @param value Pointer to store the 16-bit register value
/// @return ERROR_SUCCESS on success, error code otherwise
error_t w956d8_read_id_register0(uint16_t *value);

/// @brief Read Identification Register 1 (IR1) raw value
/// @param value Pointer to store the 16-bit register value
/// @return ERROR_SUCCESS on success, error code otherwise
error_t w956d8_read_id_register1(uint16_t *value);

/* --------------------------------------------------------------------------
 * Device Identification - High Level
 * -------------------------------------------------------------------------- */

/// @brief Read device identification information
/// @param info Pointer to store parsed device info
/// @return ERROR_SUCCESS on success, error code otherwise
error_t w956d8_read_device_info(w956d8_device_info_t *info);

/// @brief Verify device ID matches expected Winbond HyperRAM
/// @return ERROR_SUCCESS if device ID is valid, ERROR_INVALID_DEVICE otherwise
error_t w956d8_verify_device_id(void);

/* --------------------------------------------------------------------------
 * Configuration Register Access - Low Level
 * -------------------------------------------------------------------------- */

/// @brief Read Configuration Register 0 (CR0) raw value
/// @param value Pointer to store the 16-bit register value
/// @return ERROR_SUCCESS on success, error code otherwise
error_t w956d8_read_config_register0(uint16_t *value);

/// @brief Write Configuration Register 0 (CR0) raw value
/// @param value The 16-bit value to write
/// @return ERROR_SUCCESS on success, error code otherwise
error_t w956d8_write_config_register0(uint16_t value);

/// @brief Read Configuration Register 1 (CR1) raw value
/// @param value Pointer to store the 16-bit register value
/// @return ERROR_SUCCESS on success, error code otherwise
error_t w956d8_read_config_register1(uint16_t *value);

/// @brief Write Configuration Register 1 (CR1) raw value
/// @param value The 16-bit value to write
/// @return ERROR_SUCCESS on success, error code otherwise
error_t w956d8_write_config_register1(uint16_t value);

/* --------------------------------------------------------------------------
 * Configuration - High Level
 * -------------------------------------------------------------------------- */

/// @brief Get current device configuration
/// @param config Pointer to store parsed configuration
/// @return ERROR_SUCCESS on success, error code otherwise
error_t w956d8_get_config(w956d8_config_t *config);

/// @brief Set device configuration
/// @param config Pointer to configuration to apply
/// @return ERROR_SUCCESS on success, error code otherwise
error_t w956d8_set_config(const w956d8_config_t *config);

/* --------------------------------------------------------------------------
 * Individual Setting Functions (read-modify-write helpers)
 * -------------------------------------------------------------------------- */

/// @brief Set burst length
/// @param burst_length New burst length setting
/// @return ERROR_SUCCESS on success, error code otherwise
error_t w956d8_set_burst_length(w956d8_burst_length_t burst_length);

/// @brief Set initial latency
/// @param latency New initial latency setting
/// @return ERROR_SUCCESS on success, error code otherwise
error_t w956d8_set_initial_latency(w956d8_initial_latency_t latency);

/// @brief Set output drive strength
/// @param strength New drive strength setting
/// @return ERROR_SUCCESS on success, error code otherwise
error_t w956d8_set_drive_strength(w956d8_drive_strength_t strength);

/// @brief Set master clock type
/// @param clock_type New clock type setting
/// @return ERROR_SUCCESS on success, error code otherwise
error_t w956d8_set_clock_type(w956d8_clock_type_t clock_type);

/// @brief Set fixed latency enable
/// @param enable true to enable fixed 2x latency, false for variable latency
/// @return ERROR_SUCCESS on success, error code otherwise
error_t w956d8_set_fixed_latency(bool enable);

/// @brief Set partial array refresh
/// @param refresh New partial refresh setting
/// @return ERROR_SUCCESS on success, error code otherwise
error_t w956d8_set_partial_refresh(w956d8_partial_refresh_t refresh);

/// @brief Set legacy (wrapped) burst mode
/// @param enable true for legacy wrapped burst, false for linear burst
/// @return ERROR_SUCCESS on success, error code otherwise
error_t w956d8_set_legacy_burst(bool enable);

/* --------------------------------------------------------------------------
 * Memory Access Functions
 * -------------------------------------------------------------------------- */

/// @brief Read data from HyperRAM memory space
/// @param pData Pointer to buffer for read data
/// @param readAddr Memory address to read from
/// @param readSize Number of bytes to read
/// @return ERROR_SUCCESS on success, error code otherwise
error_t w956d8_mem_read(uint8_t *pData, uint32_t readAddr, uint32_t readSize);

/// @brief Write data to HyperRAM memory space
/// @param pData Pointer to data to write
/// @param writeAddr Memory address to write to
/// @param writeSize Number of bytes to write
/// @return ERROR_SUCCESS on success, error code otherwise
error_t w956d8_mem_write(uint8_t *pData, uint32_t writeAddr, uint32_t writeSize);

/* --------------------------------------------------------------------------
 * Testing
 * -------------------------------------------------------------------------- */

/// @brief Test the W956D8 HyperRAM device memory-mapped access
/// @param baseAddress Base address for memory-mapped access test
/// @return ERROR_SUCCESS if all tests pass, error code otherwise
error_t w956d8_test_device(uint32_t baseAddress);

#if defined(__cplusplus)
}
#endif

#endif /* W956D8_H */
