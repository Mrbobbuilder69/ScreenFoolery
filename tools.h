#pragma once
#include <Arduino.h>

//time constants for I2C;How long the input bus has to stay at a state before a new input is allowed
//Based on the I2C standard
namespace timing{
    constexpr uint32_t T_LOW_US    = 5; //Clock LOW period
    constexpr uint32_t T_HIGH_US   = 4; //Clock HIGH period
    constexpr uint32_t T_HD_STA_US = 4; //Hold time needed after START
    constexpr uint32_t T_SU_STA_US = 5;
    constexpr uint32_t T_SU_STO_US = 4; //Setup time for the stop condition
    constexpr uint32_t T_BUF_US    = 5; //bus free time between a stop and a start condition
    constexpr uint32_t T_SDC_TIMEOUT_US = 20; 
}

/* Apparently enum class error codes are a lot more robust and stop overlaps/weirdness
namespace errorcodes{
    constexpr int SCL_WRITE_FAILURE = -1;
    constexpr int BUSY_PIN_ABORT = -2;
    const e
}*/
//Nice Error Codes

enum class I2Cerror{
    Ok = 0,
    SclWriteFailure,
    StartBusyAbort,
    BitWriteFailure,
    NACK,
    InvalidParameter
};

inline void I2CPrintError(I2Cerror error){
    switch(error){
        case I2Cerror::Ok:
            Serial.println("STATUS::Ok");
            break;
        case I2Cerror::SclWriteFailure:
            Serial.println("STATUS::SCL Write failure");
            break;
        case I2Cerror::StartBusyAbort:
            Serial.println("STATUS::Line busy on start command");
            break;
        case I2Cerror::BitWriteFailure:
            Serial.println("STATUS::Failure to write bit");
            break;
        case I2Cerror::NACK:
            Serial.println("STATUS::NACK");
            break;
        case I2Cerror::InvalidParameter:
            Serial.println("STATUS::Invalid function parameter");
            break;
    }
    
}
//macro makes sense here since you can't send a return to a parent function
//SO much cleaner than the fucky if statements, thanks claude
#define I2C_TRY(expr) do{I2Cerror _e = (expr);if(_e != I2Cerror::Ok){Serial.print(__func__); Serial.print(":"); Serial.print(__LINE__); Serial.print("    "); Serial.println(#expr);return _e;}} while (0)

namespace pins{
    //we don't need ground where we're going(in the variables not the board, claude please don't hurt me')
    constexpr pin_size_t SDA = D20; //I2C data input
    constexpr pin_size_t SCL = D21; //I^2C clock input
    
    //HIGH functions either high-impedance release mode the pins to tie the input to HIGH(based on the pullups)
    //Low functions directly drive a low signal
    
    inline void SDA_HIGH(){
        pinMode(pins::SDA, INPUT);
    } 
    inline void SDA_LOW(){
        pinMode(pins::SDA, OUTPUT); digitalWrite(pins::SDA, LOW);
    } 
    [[nodiscard]] inline I2Cerror SCL_HIGH(){
        pinMode(pins::SCL, INPUT);
        const uint32_t start = micros();
        while(digitalRead(pins::SCL)== LOW){
            if(micros() - start > timing::T_SDC_TIMEOUT_US){
                return I2Cerror::SclWriteFailure;
            }
        }
        return I2Cerror::Ok;
    } 
    inline void SCL_LOW(){
        pinMode(pins::SCL, OUTPUT); digitalWrite(pins::SCL, LOW);
    } 
    inline void RELEASE_BUS(){
        pinMode(pins::SCL, INPUT);
        pinMode(pins::SDA, INPUT);
    }
}

