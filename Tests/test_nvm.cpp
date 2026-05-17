#include <gtest/gtest.h>
extern "C" {
#include "DAL/nvm/nvm.h"
#include "DAL/drivers.h"
#include "mocks/mock_nvm.h"
}

class NVMTest : public ::testing::Test {
protected:
    NVM_Interface_t nvm_if;

    void SetUp() override {
        // Reset file before each test
        Mock_NVM_Reset();

        // Connect mock register function to DAL register macro
        DRIVER_REGISTER(nvm, nvm_mock);

        // Initialize interface using the registered function pointer
        fp_register_nvm(&nvm_if);
    }

    void TearDown() override {
        // Clean up
        fp_unregister_nvm(&nvm_if);
        Mock_NVM_Reset();
    }
};

TEST_F(NVMTest, IsBusyReturnsFalse) {
    EXPECT_EQ(NVM_IsBusy(&nvm_if), false);
}

TEST_F(NVMTest, WriteAndReadSingleByte) {
    uint8_t write_data = 0xAA;
    uint8_t read_data = 0x00;

    EXPECT_EQ(NVM_Write(&nvm_if, 0, &write_data, 1), NVM_RESULT_OK);
    EXPECT_EQ(NVM_Read(&nvm_if, 0, &read_data, 1), NVM_RESULT_OK);
    EXPECT_EQ(read_data, 0xAA);
}

TEST_F(NVMTest, WriteAndReadMultipleBytes) {
    uint8_t write_data[4] = {0x11, 0x22, 0x33, 0x44};
    uint8_t read_data[4] = {0};

    EXPECT_EQ(NVM_Write(&nvm_if, 100, write_data, 4), NVM_RESULT_OK);
    EXPECT_EQ(NVM_Read(&nvm_if, 100, read_data, 4), NVM_RESULT_OK);

    for (int i = 0; i < 4; i++) {
        EXPECT_EQ(read_data[i], write_data[i]);
    }
}

TEST_F(NVMTest, EraseSector) {
    uint8_t write_data[4] = {0xDE, 0xAD, 0xBE, 0xEF};
    uint8_t read_data[4] = {0};

    // Write some data
    EXPECT_EQ(NVM_Write(&nvm_if, 0, write_data, 4), NVM_RESULT_OK);

    // Erase first sector
    EXPECT_EQ(NVM_Erase(&nvm_if, 0, nvm_if.sector_size), NVM_RESULT_OK);

    // Read back, should be 0xFF
    EXPECT_EQ(NVM_Read(&nvm_if, 0, read_data, 4), NVM_RESULT_OK);

    for (int i = 0; i < 4; i++) {
        EXPECT_EQ(read_data[i], 0xFF);
    }
}

TEST_F(NVMTest, ErrorHandlingOutOfBounds) {
    uint8_t data = 0x00;

    // Try to write exactly at the boundary + 1 byte
    EXPECT_EQ(NVM_Write(&nvm_if, nvm_if.total_size, &data, 1), NVM_RESULT_INVALID_PARAM);

    // Try to read out of bounds
    EXPECT_EQ(NVM_Read(&nvm_if, nvm_if.total_size, &data, 1), NVM_RESULT_INVALID_PARAM);

    // Try to erase out of bounds
    EXPECT_EQ(NVM_Erase(&nvm_if, nvm_if.total_size, nvm_if.sector_size), NVM_RESULT_INVALID_PARAM);
}

TEST_F(NVMTest, ErrorHandlingAlignment) {
    // Erase address not aligned to sector
    EXPECT_EQ(NVM_Erase(&nvm_if, 1, nvm_if.sector_size), NVM_RESULT_ALIGNMENT_ERR);

    // Erase size not aligned to sector
    EXPECT_EQ(NVM_Erase(&nvm_if, 0, nvm_if.sector_size - 1), NVM_RESULT_ALIGNMENT_ERR);
}

TEST_F(NVMTest, PersistenceTest) {
    uint8_t write_data = 0x55;
    uint8_t read_data = 0x00;

    // Step 1: Write data
    EXPECT_EQ(NVM_Write(&nvm_if, 500, &write_data, 1), NVM_RESULT_OK);

    // Step 2: Unregister and simulate system close
    fp_unregister_nvm(&nvm_if);

    // Step 3: Register again WITHOUT calling Reset (to keep the file)
    fp_register_nvm(&nvm_if);

    // Step 4: Read back
    EXPECT_EQ(NVM_Read(&nvm_if, 500, &read_data, 1), NVM_RESULT_OK);
    EXPECT_EQ(read_data, 0x55);
}
