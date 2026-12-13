#include "arduinoutils.h"
#include "tools.h"
#include "bitbash.h"
#include "images.h"
size_t written_chars = 0;
bool discarding = false;
char command_buf[serialcommands::CHAR_BUF_MAX];
static void ProcessSerialCommand(){
    using namespace serialcommands;
    str_view commandData(command_buf, written_chars);
    //Big if else block is fine for now since I can't deal with function pointers
    if(commandData == "Hello there"){
        Serial.println("General Kenobi");
    }
    else if(commandData == "OLED::On"){
        I2Cerror result = OLED::BashStartSequence();
        I2CPrintError(result);
    }
    else if(commandData == "OLED::ScreenFullOn") {
        const uint8_t testCommands[] = {
      0x8D, 0x14, //Enable the charge pump
      0xAF, //turn the display on
      0xA5 //turn on every single pixel regardless of what's in ram
      };
      I2Cerror result = OLED::BashCommands(testCommands, 4);
      I2CPrintError(result);
    }
    else if(commandData == "OLED::Off"){
        const uint8_t offCommands[] = {
            0xAE, 0x8D, 0x10
        };
      I2Cerror result = OLED::BashCommands(offCommands, 3);
      I2CPrintError(result);
        
    }
    else if(commandData == "OLED::Amogus"){
        I2Cerror result = OLED::BashDraw(images::amogus,448,{0,55},{0,7});
        I2CPrintError(result);
    }
    else{
        Serial.println("Unrecognised command dumbass");
    }
    Serial.println("---------");
    written_chars = 0;
}

//Brain damage time here, fixed this with claude, in future rewrite this yourself
void serialcommands::ReadSerialCommands(){
    //1. Check if there's any data in the serial link, read it, and pass it to the buffer
    //a while loop only reads bytes that have already arrived, so it doesn't block the arduino either
    while(Serial.available() > 0){
        char data = static_cast<char>(Serial.read());
        if(discarding){
            if(data == '\n'){
                discarding = false;
            }
            continue;
        }
        
        if(data == '\r') continue;
        //command is finished, handle the command and reset the buffer
        else if(data == '\n'){
            if(written_chars > 0){
                ProcessSerialCommand();
            }
            continue;
        }
        if(written_chars >= CHAR_BUF_MAX-1){
            Serial.println("ERROR::COMMAND::Text buffer has exceeded capacity, resetting and ignoring");
            written_chars = 0;
            discarding = true;
            continue;
        }
        command_buf[written_chars] = data;
        written_chars ++;
    }
}


