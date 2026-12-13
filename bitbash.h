#pragma once
#include "tools.h"
#include <stdint.h>

//This is just for learning
//Just to make myself feel dumb, this is what a normal implementation using the wire library looks like:
/*
Wire.beginTransmission(0x3C);
Wire.write(0x00);                     
Wire.write(initCmds, sizeof initCmds);  
uint8_t status = Wire.endTransmission();
*/
//Gotta love 200 lines of code where 4 can be done XD
namespace bitbash{
    //Begins the I2C process and checks if the line is already busy

    I2Cerror StartI2C();
    I2Cerror StopI2C();
    I2Cerror R_StartI2C();
    I2Cerror WriteBitI2C(bool value);
    I2Cerror ReadBitI2C(bool& value);
    I2Cerror WriteByteI2C(uint8_t data);
    
    //These all act as wrappers for the transaction function, just to be able to deal with errors
    //Pointers allow ANY block of bytes, including regular non-dynamic arrays
    
    /* This is the control bit/OLED screen overload, not really bothered to implement another one for no control bit
    addr8: Fancy 8 bit adress, combined a 7 bit adress and a R/W# bit, callerside responsability
    control: specific to the screen I want to drive, something something tells the screen what the byte stream contains
    */
    I2Cerror WriteTransaction(uint8_t addr8, uint8_t control, const uint8_t* data, size_t n);
    
}

namespace OLED{
    struct byte_range{
        size_t min;
        size_t max;
        bool isBounded(size_t l, size_t h) const {
            return min >= l && max <= h && min <= max;
        }
        size_t length(){
            return max-min;
        }
    };
    //
    extern uint8_t frame_buffer[1024]; 
    constexpr uint8_t SSD1306_ADDR = 0x78;
    //Send specifically commands to the screen
    I2Cerror BashCommands(const uint8_t* commands, size_t n);
    //Send specifically data to the screen
    I2Cerror BashData(const uint8_t* commands, size_t n);
    I2Cerror BashStartSequence();
    //Frame data needs to be sent such that every column width bytes a new page starts. Also note that for now you can only start an image at page tops(i'll implement something later but not bothered right now)
    I2Cerror BashDraw(const uint8_t* frame_data, size_t n, byte_range columnRange, byte_range pageRange);
}