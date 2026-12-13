#include "bitbash.h"
#include "tools.h"


//################
//Start and stop I2C
//################

//Starts the I2C input
//gotta get in the habit of returning and checking for error codes in embedded programming
I2Cerror bitbash::StartI2C(){
    //set both inpit pins to high(i.e low impedance so the pulldowns in the I2C write high)
    I2C_TRY(pins::SCL_HIGH());
    pins::SDA_HIGH();
    //delay to allow time for reading and check if either pin is currently being set, if so error out
    delayMicroseconds(timing::T_BUF_US);
    if(digitalRead(pins::SCL) == LOW || digitalRead(pins::SDA) == LOW){
        return I2Cerror::StartBusyAbort;
    }
    
    pins::SDA_LOW();
    delayMicroseconds(timing::T_HD_STA_US);
    pins::SCL_LOW();
    return I2Cerror::Ok;
}

I2Cerror bitbash::StopI2C(){
    
    pins::SDA_LOW(); //force SDA low to prepare the transmitter for the next bit
    delayMicroseconds(timing::T_LOW_US); //wait the time neded to go down to low
    I2C_TRY(pins::SCL_HIGH());
    //Release and pull up to high the SCL pin, essentially just clock pulsing
    delayMicroseconds(timing::T_SU_STO_US); //Wait the stop setup time requirement
    pins::SDA_HIGH();
     //release the SDA pin while SCL is still high, therefore the stop signal is finally actually sent and the bus is free
    delayMicroseconds(timing::T_BUF_US); //No new signals can be sent to the bus until this time has passed
    return I2Cerror::Ok;
}
I2Cerror bitbash::R_StartI2C(){
    pins::SDA_HIGH();                                  // release SDA while SCL is low (legal)
    delayMicroseconds(timing::T_LOW_US);
    I2C_TRY(pins::SCL_HIGH());
    delayMicroseconds(timing::T_SU_STA_US);            // add T_SU_STA_US = 5 to timing
    pins::SDA_LOW();                                   // SDA falls while SCL is high = START
    delayMicroseconds(timing::T_HD_STA_US);
    pins::SCL_LOW();
    return I2Cerror::Ok;
}



//################
//Transfer data
//################
I2Cerror bitbash::WriteBitI2C(bool value){
    //SCL should be low on entry since starts fixes the clock low, we start a new cycle
    //set the value of the SDA pin appropriately
    if(value) pins::SDA_HIGH();
    else pins::SDA_LOW();
    delayMicroseconds(timing::T_LOW_US);
    I2C_TRY(pins::SCL_HIGH());
    if(value && digitalRead(pins::SDA)==LOW){
        return I2Cerror::BitWriteFailure;
    }
    delayMicroseconds(timing::T_HIGH_US);
    pins::SCL_LOW();
    return I2Cerror::Ok;
}

I2Cerror bitbash::ReadBitI2C(bool& value){
    pins::SDA_HIGH();
    delayMicroseconds(timing::T_LOW_US);
    I2C_TRY(pins::SCL_HIGH());
    value = digitalRead(pins::SDA);
    delayMicroseconds(timing::T_HIGH_US);
    pins::SCL_LOW();
    return I2Cerror::Ok;
}

I2Cerror bitbash::WriteByteI2C(uint8_t data){
    //spec specifically requires big-endian(i.e most sigificant bits first), so we need to send the data in reverse order
    uint8_t mask = 0b10000000;
    for(int i = 0; i<8; i++){
        bool dataBit = data & mask;
        //digital write might fail=
        I2C_TRY(WriteBitI2C(dataBit));
        mask >>= 1;
    }
    //after writing a bit I2C requires the sender recieve and process the acknowledgement bit(general kenobi, you are a bold one ACK ACK ACK ACK)
    bool ack = false;
    //Surely there's a better or faster or cleaner way to log errors than this many if statements
    /*
    if(ackFailure != I2Cerror::Ok){
        Serial.print("I2C::ERROR::WTF::Byte write operation failed as ack bit didn't work properly");
        return ackFailure;
    }*/
    I2C_TRY(ReadBitI2C(ack)); //yup
    if(ack){
        return I2Cerror::NACK;
    }
    return I2Cerror::Ok;
}
//needs to be private since we don't want random callers having acess to this, remember just because you covered it in lectures doesnt mean the info needs to be dumped after the exam is over XD
static I2Cerror Transaction(uint8_t addr8, uint8_t control, const uint8_t* data, size_t n){
    I2C_TRY(bitbash::StartI2C());
    I2C_TRY(bitbash::WriteByteI2C(addr8));
    I2C_TRY(bitbash::WriteByteI2C(control));
    for(size_t i = 0; i<n;i++){
        I2C_TRY(bitbash::WriteByteI2C(data[i]));
    }
    return I2Cerror::Ok;
}
I2Cerror bitbash::WriteTransaction(uint8_t addr8, uint8_t control, const uint8_t* data, size_t n){
    //run the transaction and see if it errors out
    I2Cerror result = Transaction(addr8, control, data, n);
    //if it doesn't or there's a NACK back, don't release the bus and pass out the error code
    if(result == I2Cerror::NACK || result == I2Cerror::Ok){
        I2Cerror stopResult = StopI2C();
        return (result != I2Cerror::Ok) ? result : stopResult;
    }
    //otherwise some fucky shit is going on, RELEASE THE BUS!!!, then return the error
    if(result != I2Cerror::StartBusyAbort){
        pins::RELEASE_BUS();
    }
    return result;
}



//################
//OLED Screen writing 
//################

//After the I2C adress, the screen needs to differentiate the following stream between data and commands
//This is done via the control byte as above, with the leftmost bit being the continuiation bit(weather this is continuing a previous stream or not, then 0 for a command or 1 for a datastream, then all 0s)
//Data is written directly into RAM, so command arguments are just commands themselves
uint8_t OLED::frame_buffer[1024];

I2Cerror OLED::BashCommands(const uint8_t* commands, size_t n){
    return bitbash::WriteTransaction(SSD1306_ADDR,0x00,commands,n);
}
I2Cerror OLED::BashData(const uint8_t* commands, size_t n){
    return bitbash::WriteTransaction(SSD1306_ADDR,0x40,commands,n);
}

I2Cerror OLED::BashStartSequence(){
    const uint8_t startSequence[] = {
        0xAE, //Display off and avoids showing random shit during init
        0xD5, 0x80, //Clock divide ratio and oscillator frequency to give a 100hZ refresh rate(might need to be edited later)
        0xA8, 0x3F, //Multiplex ratio(number of rows on the display scans munus 1, 63)
        0xD3, 0x00, //Display offset set to 0
        0x40, //Which memory row is shown at the top of the screen(specifically row 0 here)
        0x8D, 0x14, //Setting the charge pump on
        0x20, 0x00, //Memory adress mode set to horizontal: After each byte, the write position moves to the next column
        0xA1, 0xC8, //Makes the image right way up(use C0 if the image is upside down)
        0xDA, 0x12, //COM pins hardware config
        0x81, 0xCF, //Set the contrast(00-FF), some value right now
        0xD9, 0xF1, //Pre-charge
        0xDb, 0x40, //Voltage level used for unselected rows
        0xA4, //Display ON
        0xA6, //Normal display mode(i.e 1 lights a pixel)

    };
    //clears the screen when the screen is initialised
    I2C_TRY(BashCommands(startSequence,24));
    I2C_TRY(BashDraw(frame_buffer, 1024, {0,127}, {0,7}));
    const uint8_t on[] = {0xAF};
    return BashCommands(on, 1);
}
//I need to write software that converts images to frame data, probably some sort of primitive draw function and some sort of read in image function
I2Cerror OLED::BashDraw(const uint8_t* frame_data, size_t n, byte_range columnRange, byte_range pageRange){
    
    if(!pageRange.isBounded(0,7) || !columnRange.isBounded(0,127)) 
    return I2Cerror::InvalidParameter;
    
    size_t minbytes = (columnRange.length()+1)*(pageRange.length()+1);
    if(minbytes != n) return I2Cerror::InvalidParameter;
    
    //set the adress range to the bits we actually want to edit then send the data
    const uint8_t windowCommands[] = {
        0x21, static_cast<uint8_t>(columnRange.min) , static_cast<uint8_t>(columnRange.max), //Column start and end adress, i.e x coordinate
        0x22, static_cast<uint8_t>(pageRange.min), static_cast<uint8_t>(pageRange.max)
    };
    //Don't foret most functions return error codes and have to be tried rather than just called
    I2C_TRY(BashCommands(windowCommands, 6));
    I2C_TRY(BashData(frame_data, n));
    size_t i = 0;
    for(size_t page = pageRange.min;page <= pageRange.max;page++ ){
        for(size_t column = columnRange.min; column <= columnRange.max; column++){
            size_t index = page*128 + column;
            frame_buffer[index] = frame_data[i];
            i++;
        }
    }
    return I2Cerror::Ok;
}



