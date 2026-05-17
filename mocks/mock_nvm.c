#include "mock_nvm.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*------------------------------------------------------------------------------
------
------    Defines and Types
------
------------------------------------------------------------------------------*/
#define MOCK_NVM_TOTAL_SIZE (64 * 1024) // 64KB
#define MOCK_NVM_PAGE_SIZE  (256)
#define MOCK_NVM_SECTOR_SIZE (4096)

/*------------------------------------------------------------------------------
------
------    Private variables
------
------------------------------------------------------------------------------*/
static const char* mock_filepath = "nvm_mock.bin";
static FILE* mock_file_handle = NULL;

/*------------------------------------------------------------------------------
------
------    Private Functions
------
------------------------------------------------------------------------------*/
static NVM_Result_t mock_nvm_read(struct NVM_Interface* nvm_interface, uint32_t address, uint8_t* buffer, uint32_t size)
{
    if (!mock_file_handle) return NVM_RESULT_HW_ERR;
    if (address + size > nvm_interface->total_size) return NVM_RESULT_INVALID_PARAM;

    fseek(mock_file_handle, address, SEEK_SET);
    size_t read_bytes = fread(buffer, 1, size, mock_file_handle);
    if (read_bytes != size) return NVM_RESULT_HW_ERR;

    return NVM_RESULT_OK;
}

static NVM_Result_t mock_nvm_write(struct NVM_Interface* nvm_interface, uint32_t address, const uint8_t* data, uint32_t size)
{
    if (!mock_file_handle) return NVM_RESULT_HW_ERR;
    if (address + size > nvm_interface->total_size) return NVM_RESULT_INVALID_PARAM;

    // NVM hardware requires checking alignment or boundary, but here we just simulate the write
    fseek(mock_file_handle, address, SEEK_SET);
    size_t written_bytes = fwrite(data, 1, size, mock_file_handle);
    fflush(mock_file_handle);

    if (written_bytes != size) return NVM_RESULT_HW_ERR;

    return NVM_RESULT_OK;
}

static NVM_Result_t mock_nvm_erase(struct NVM_Interface* nvm_interface, uint32_t address, uint32_t size)
{
    if (!mock_file_handle) return NVM_RESULT_HW_ERR;
    if (address + size > nvm_interface->total_size) return NVM_RESULT_INVALID_PARAM;
    if (size % nvm_interface->sector_size != 0) return NVM_RESULT_ALIGNMENT_ERR;
    if (address % nvm_interface->sector_size != 0) return NVM_RESULT_ALIGNMENT_ERR;

    uint8_t* erase_buf = (uint8_t*)malloc(size);
    if (!erase_buf) return NVM_RESULT_HW_ERR;
    memset(erase_buf, 0xFF, size);

    fseek(mock_file_handle, address, SEEK_SET);
    size_t written_bytes = fwrite(erase_buf, 1, size, mock_file_handle);
    fflush(mock_file_handle);
    free(erase_buf);

    if (written_bytes != size) return NVM_RESULT_HW_ERR;

    return NVM_RESULT_OK;
}

static NVM_Result_t mock_nvm_is_busy(struct NVM_Interface* nvm_interface)
{
    (void)nvm_interface;
    // return OK (0) means false in bool context, so it's not busy
    return NVM_RESULT_OK;
}

/*------------------------------------------------------------------------------
------
------    Global Functions
------
------------------------------------------------------------------------------*/
void register_nvm_mock(NVM_Interface_t* nvm_interface)
{
    if (!nvm_interface) return;

    nvm_interface->total_size = MOCK_NVM_TOTAL_SIZE;
    nvm_interface->page_size = MOCK_NVM_PAGE_SIZE;
    nvm_interface->sector_size = MOCK_NVM_SECTOR_SIZE;
    nvm_interface->instance = NULL;

    nvm_interface->read = mock_nvm_read;
    nvm_interface->write = mock_nvm_write;
    nvm_interface->erase = mock_nvm_erase;
    nvm_interface->is_busy = mock_nvm_is_busy;

    if (!mock_file_handle) {
        // Open existing file or create a new one
        mock_file_handle = fopen(mock_filepath, "r+b");
        if (!mock_file_handle) {
            mock_file_handle = fopen(mock_filepath, "w+b");
        }

        // Ensure the file matches the NVM total size
        if (mock_file_handle) {
            fseek(mock_file_handle, 0, SEEK_END);
            long current_size = ftell(mock_file_handle);
            if (current_size < nvm_interface->total_size) {
                uint32_t diff = nvm_interface->total_size - current_size;
                uint8_t* init_buf = (uint8_t*)malloc(diff);
                if (init_buf) {
                    memset(init_buf, 0xFF, diff); // NVM erased state is 0xFF
                    fwrite(init_buf, 1, diff, mock_file_handle);
                    free(init_buf);
                    fflush(mock_file_handle);
                }
            }
        }
    }
}

void unregister_nvm_mock(NVM_Interface_t* nvm_interface)
{
    if (mock_file_handle) {
        fclose(mock_file_handle);
        mock_file_handle = NULL;
    }
    if (nvm_interface) {
        nvm_interface->read = NULL;
        nvm_interface->write = NULL;
        nvm_interface->erase = NULL;
        nvm_interface->is_busy = NULL;
    }
}

void Mock_NVM_SetFilePath(const char* filepath)
{
    mock_filepath = filepath;
}

void Mock_NVM_Reset(void)
{
    if (mock_file_handle) {
        fclose(mock_file_handle);
        mock_file_handle = NULL;
    }
    remove(mock_filepath);
}
